#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace net
{
	// The port a server uses when none is given, and the one a client assumes.
	constexpr uint16_t DEFAULT_PORT = 7777;

	struct Address
	{
		std::string host;
		uint16_t port;
	};

	// "1..65535" with nothing else around it.
	std::optional<uint16_t> parse_port(std::string_view text);

	// What a player types to join: "host", "host:port", "[ipv6]" or "[ipv6]:port". A bare IPv6
	// address (more than one ':') is all host. Surrounding spaces are ignored; the port
	// defaults to DEFAULT_PORT. nullopt if the host is empty or the port isn't valid.
	std::optional<Address> parse_address(std::string_view text);
}
