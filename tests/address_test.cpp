#include <catch2/catch_test_macros.hpp>
#include "net/address.hpp"

namespace
{
	bool is(const std::optional<net::Address> &address, const std::string &host, uint16_t port)
	{
		return address && address->host == host && address->port == port;
	}
}

TEST_CASE("join addresses parse with and without a port")
{
	CHECK(is(net::parse_address("192.168.1.20"), "192.168.1.20", net::DEFAULT_PORT));
	CHECK(is(net::parse_address("192.168.1.20:9000"), "192.168.1.20", 9000));
	CHECK(is(net::parse_address("  my-pc.local:7778 "), "my-pc.local", 7778));
	CHECK(is(net::parse_address("localhost"), "localhost", net::DEFAULT_PORT));
	CHECK(is(net::parse_address("::1"), "::1", net::DEFAULT_PORT));
	CHECK(is(net::parse_address("fe80::1:2"), "fe80::1:2", net::DEFAULT_PORT));
	CHECK(is(net::parse_address("[::1]"), "::1", net::DEFAULT_PORT));
	CHECK(is(net::parse_address("[::1]:9000"), "::1", 9000));
}

TEST_CASE("bad join addresses are refused")
{
	for (const char *text : {"", "   ", ":7777", "host:", "host:0", "host:65536", "host:77x", "host:-1",
	                         "[::1", "[]:7777", "[::1]x", "[::1]:", "two words"})
	{
		INFO(text);
		CHECK_FALSE(net::parse_address(text).has_value());
	}
}

TEST_CASE("ports parse strictly")
{
	CHECK(net::parse_port("1") == 1);
	CHECK(net::parse_port("65535") == 65535);
	CHECK_FALSE(net::parse_port("").has_value());
	CHECK_FALSE(net::parse_port("0").has_value());
	CHECK_FALSE(net::parse_port("+5").has_value());
	CHECK_FALSE(net::parse_port("5 ").has_value());
}
