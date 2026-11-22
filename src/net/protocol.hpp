#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace net
{
	constexpr uint32_t PROTOCOL_VERSION = 1;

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
	};
	
	
	struct Message
	{
		MessageType type;
		std::vector<std::byte> payload;
	};

}
