#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace net
{
	constexpr uint32_t PROTOCOL_VERSION = 2; // 2: clients must send Ping

	// frame [u16 payload_len][u8 MessageType][payload_len bytes]
	constexpr size_t HEADER_SIZE = 3;
	constexpr uint16_t MAX_PAYLOAD = UINT16_MAX;
	
	enum class MessageType : uint8_t
	{
		Hello = 1, // client-> server
		Welcome = 2, // server -> client
		Reject = 3, // server -> client
		Command = 4, // client-> server
		Snapshot = 5, // server -> client
		Ping = 6, // client -> server, empty payload; proves the client is alive
	};

	// A client sends a Ping at least this often, from the moment it connects (including while
	// waiting for the other player). Any message counts, but a client that is idle sends nothing
	// else, so it must ping.
	constexpr std::chrono::seconds PING_INTERVAL{1};
	// The server drops a client it hears nothing from for this long: a hung client, or one whose
	// machine or network went away without closing the connection.
	constexpr std::chrono::seconds HEARTBEAT_TIMEOUT{5};
	
	
	struct Message
	{
		MessageType type;
		std::vector<std::byte> payload;
	};

}
