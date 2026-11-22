#pragma once
#include <cstdint>
#include <optional>
#include <sys/socket.h>

#include "protocol.hpp"

namespace net
{
	// Server: create a TCP socket bound to `port` and listening. Returns the fd, or -1 on failure.
	int listen_on(uint16_t port);

	// Server: block until a client connects. Returns the new connection's fd, or -1 on failure.
	int accept_client(int listen_fd);

	// Client: resolve `host` and connect to it. Returns the connected fd, or -1 on failure.
	int connect_to(const char *host, uint16_t port);

	// Write one framed message: [u16 payload_len][u8 type][payload]. False if the connection failed.
	bool send_message(int fd, const Message &message);

	// Block until one full framed message arrives. nullopt if the peer closed, an error occurred,
	// or the frame was invalid.
	std::optional<Message> recv_message(int fd);
}
