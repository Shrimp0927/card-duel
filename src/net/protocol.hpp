#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace net
{
	constexpr uint32_t PROTOCOL_VERSION = 3; // 2: clients must send Ping. 3: PHASE::BREAK

	// The conversation, in order:
	//   1. Client connects and sends Hello. Server replies Welcome (with the seat) or Reject,
	//      then closes the connection on Reject.
	//   2. The client waits. Nothing else arrives until both seats are welcomed and the match
	//      has started; the first Snapshot is the signal that it has.
	//   3. During the match the server sends a Snapshot every sim step and the client sends
	//      Commands. The server closes the connection when the match ends (game over, or a
	//      player left); the last Snapshot shows why.
	// The client sends Pings throughout, from step 1 (see PING_INTERVAL).
	//
	// RULE: Commands sent before the client has received its first Snapshot are ignored. The
	// server doesn't queue them and doesn't reply; the client must wait for the first Snapshot
	// (phase CLASS) and then send them. A Command the sim finds illegal is ignored the same way:
	// the next Snapshots are the only answer a client gets.

	// frame [u16 payload_len][u8 MessageType][payload_len bytes]
	constexpr size_t HEADER_SIZE = 3;
	constexpr uint16_t MAX_PAYLOAD = UINT16_MAX;
	
	enum class MessageType : uint8_t
	{
		Hello = 1, // client-> server
		Welcome = 2, // server -> client
		Reject = 3, // server -> client
		Command = 4, // client-> server; only after the first Snapshot (see RULE above)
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
