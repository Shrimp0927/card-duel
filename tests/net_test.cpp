#include <cstddef>
#include <optional>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include <sys/socket.h>
#include <unistd.h>
#include "net/socket.hpp"

namespace
{
	struct SocketPair
	{
		int a = -1;
		int b = -1;
		SocketPair()
		{
			int fds[2];
			REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
			a = fds[0];
			b = fds[1];
		}
		~SocketPair()
		{
			if (a >= 0) ::close(a);
			if (b >= 0) ::close(b);
		}
	};
};

TEST_CASE("framed messages round trip")
{
	SocketPair pair;
	const net::Message sent{net::MessageType::Command, {std::byte{1}, std::byte{4}, std::byte{3}}};
	const net::Message empty{net::MessageType::Hello, {}};

	REQUIRE(net::send_message(pair.a, sent));
	REQUIRE(net::send_message(pair.a, empty));

	const std::optional<net::Message> first = net::recv_message(pair.b);
	REQUIRE(first.has_value());
	CHECK(first->type == net::MessageType::Command);
	CHECK(first->payload == sent.payload);

	const std::optional<net::Message> second = net::recv_message(pair.b);
	REQUIRE(second.has_value());
	CHECK(second->type == net::MessageType::Hello);
	CHECK(second->payload.empty());
}

TEST_CASE("recv_message rejects unknown message types")
{
	SocketPair pair;
	const std::byte frame[] = {std::byte{0}, std::byte{0}, std::byte{200}};
	REQUIRE(::send(pair.a, frame, sizeof(frame), 0) == sizeof(frame));
	CHECK_FALSE(net::recv_message(pair.b).has_value());
}

TEST_CASE("recv_message fails when the peer closes mid-frame")
{
	SocketPair pair;
	const std::byte partial[] = {std::byte{5}, std::byte{0}, std::byte{4}, std::byte{1}};
	REQUIRE(::send(pair.a, partial, sizeof(partial), 0) == sizeof(partial));
	::close(pair.a);
	pair.a = -1;
	CHECK_FALSE(net::recv_message(pair.b).has_value());
}
