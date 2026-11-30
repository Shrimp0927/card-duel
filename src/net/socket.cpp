#include "socket.hpp"

#include <algorithm>
#include <cerrno>
#include <string>
#include <vector>

#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/types.h>
#include <unistd.h>

namespace net
{
	namespace
	{
		// Game messages are small and latency-sensitive, send each immediately
		void tcp_nodelay(int fd)
		{
			const int on = 1;
			::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
		}

		// TCP is a byte stream: one recv() may return only part of what was sent. Loop until exactly `n` bytes
		bool recv_exact(int fd, std::byte *buf, std::size_t n)
		{
			while (n > 0)
			{
				const ssize_t r = ::recv(fd, buf, n, 0);
				if (r == 0) return false; // peer closed the connection
				if (r < 0)
				{
					if (errno == EINTR) continue; // interrupted by a signal, retry
					return false;
				}
				buf += r;
				n -= static_cast<std::size_t>(r);
			}
			return true;
		}

		// send() may also write only part of the buffer. Loop until all `n` bytes are written.
		// MSG_NOSIGNAL: if the peer has gone away, fail with EPIPE instead of raising SIGPIPE, which would kill the process
		bool send_all(int fd, const std::byte *buf, std::size_t n)
		{
			while (n > 0)
			{
				const ssize_t w = ::send(fd, buf, n, MSG_NOSIGNAL);
				if (w < 0)
				{
					if (errno == EINTR) continue;
					return false;
				}
				buf += w;
				n -= static_cast<std::size_t>(w);
			}
			return true;
		}

		bool connect_with_timeout(int fd, const sockaddr *address, socklen_t length,
		                          std::chrono::milliseconds timeout, const std::stop_token &stop)
		{
			if (::connect(fd, address, length) == 0) return true;
			if (errno != EINPROGRESS) return false;

			const auto deadline = std::chrono::steady_clock::now() + timeout;
			while (!stop.stop_requested())
			{
				const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
				if (left.count() <= 0) return false;
				pollfd waiting{fd, POLLOUT, 0};
				const int ready = ::poll(&waiting, 1, static_cast<int>(std::min<long long>(left.count(), 100)));
				if (ready < 0 && errno != EINTR) return false;
				if (ready <= 0) continue;

				int error = 0;
				socklen_t size = sizeof(error);
				::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size);
				return error == 0;
			}
			return false;
		}

		bool is_known_type(uint8_t type)
		{
			return type >= static_cast<uint8_t>(MessageType::Hello) &&
				type <= static_cast<uint8_t>(MessageType::Ping);
		}

		int bind_and_listen(int family, uint16_t port)
		{
			const int fd = ::socket(family, SOCK_STREAM | SOCK_CLOEXEC, 0);
			if (fd < 0) return -1;

			// Allow restarting the server right away instead of failing with "address in use" while the previous socket is still in TIME_WAIT.
			const int on = 1;
			::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

			int bound = -1;
			if (family == AF_INET6)
			{
				// Dual-stack: accept IPv4 clients on the IPv6 socket too.
				const int off = 0;
				::setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off));

				sockaddr_in6 addr{};
				addr.sin6_family = AF_INET6;
				addr.sin6_addr = in6addr_any;
				addr.sin6_port = htons(port);
				bound = ::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr));
			}
			else
			{
				sockaddr_in addr{};
				addr.sin_family = AF_INET;
				addr.sin_addr.s_addr = htonl(INADDR_ANY);
				addr.sin_port = htons(port);
				bound = ::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr));
			}

			if (bound < 0 || ::listen(fd, SOMAXCONN) < 0)
			{
				::close(fd);
				return -1;
			}
			return fd;
		}
	}

	int listen_on(uint16_t port)
	{
		const int fd = bind_and_listen(AF_INET6, port);
		if (fd >= 0) return fd;
		return bind_and_listen(AF_INET, port);
	}

	int accept_client(int listen_fd)
	{
		while (true)
		{
			const int fd = ::accept4(listen_fd, nullptr, nullptr, SOCK_CLOEXEC);
			if (fd >= 0)
			{
				tcp_nodelay(fd);
				return fd;
			}
			// EINTR: interrupted by a signal. ECONNABORTED: the client gave up before we
			// accepted it. Neither is a problem with the listening socket, so keep waiting.
			if (errno == EINTR || errno == ECONNABORTED) continue;
			return -1;
		}
	}

	int connect_to(const char *host, uint16_t port, std::chrono::milliseconds timeout, std::stop_token stop)
	{
		addrinfo hints{};
		hints.ai_family = AF_UNSPEC; // IPv4 or IPv6, whatever `host` resolves to
		hints.ai_socktype = SOCK_STREAM;

		addrinfo *results = nullptr;
		const std::string port_str = std::to_string(port);
		if (::getaddrinfo(host, port_str.c_str(), &hints, &results) != 0) return -1;

		// A host can resolve to several addresses; use the first one that accepts a connection.
		int fd = -1;
		for (addrinfo *ai = results; ai != nullptr && !stop.stop_requested(); ai = ai->ai_next)
		{
			// Non-blocking so a host that never answers can time out (a blocking connect waits
			// about 2 minutes) and so `stop` can cut the wait short.
			fd = ::socket(ai->ai_family, ai->ai_socktype | SOCK_CLOEXEC | SOCK_NONBLOCK, ai->ai_protocol);
			if (fd < 0) continue;
			if (connect_with_timeout(fd, ai->ai_addr, ai->ai_addrlen, timeout, stop))
			{
				::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) & ~O_NONBLOCK); // the rest is blocking I/O
				break;
			}
			::close(fd);
			fd = -1;
		}
		::freeaddrinfo(results);

		if (fd >= 0) tcp_nodelay(fd);
		return fd;
	}

	bool send_message(int fd, const Message &message)
	{
		if (message.payload.size() > MAX_PAYLOAD) return false;
		const auto len = static_cast<uint16_t>(message.payload.size());

		// Build the whole frame in one buffer so it goes out in a single send() call.
		std::vector<std::byte> frame(HEADER_SIZE + len);
		frame[0] = static_cast<std::byte>(len & 0xFF); // length, little-endian
		frame[1] = static_cast<std::byte>(len >> 8);
		frame[2] = static_cast<std::byte>(message.type);
		for (std::size_t i = 0; i < len; ++i)
			frame[HEADER_SIZE + i] = message.payload[i];

		return send_all(fd, frame.data(), frame.size());
	}

	std::optional<Message> recv_message(int fd)
	{
		std::byte header[HEADER_SIZE];
		if (!recv_exact(fd, header, HEADER_SIZE)) return std::nullopt;

		const uint16_t len = static_cast<uint16_t>(
			std::to_integer<uint16_t>(header[0]) | (std::to_integer<uint16_t>(header[1]) << 8));
		const auto type = std::to_integer<uint8_t>(header[2]);

		// Reject frames we don't understand rather than guessing; the caller should then
		// close the connection.
		if (len > MAX_PAYLOAD || !is_known_type(type)) return std::nullopt;

		Message message{static_cast<MessageType>(type), std::vector<std::byte>(len)};
		if (!recv_exact(fd, message.payload.data(), len)) return std::nullopt;
		return message;
	}
}
