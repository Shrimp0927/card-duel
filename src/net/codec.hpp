#pragma once
#include <cstdint>
#include <optional>
#include "protocol.hpp"
#include "../sim/command.hpp"
#include "../sim/sim_state.hpp"

// Payload layouts for each MessageType. All multi-byte integers are little-endian.
// Decoders return nullopt if the message has the wrong type, the wrong size, or a value out of
// range, so callers never act on a malformed message.
namespace net
{
	enum class RejectReason : uint8_t
	{
		VersionMismatch = 1, // Hello carried a different PROTOCOL_VERSION
		ServerFull = 2,      // both seats are taken
		BadHello = 3,        // first message wasn't a valid Hello
	};

	// What a client asks for. The server adds the player id from the connection it came in on,
	// so a client can't act for the other seat.
	struct ClientCommand
	{
		sim::CommandType type;
		uint8_t arg;
	};

	// Hello: [u32 protocol_version]
	Message encode_hello(uint32_t version = PROTOCOL_VERSION);
	std::optional<uint32_t> decode_hello(const Message &message);

	// Welcome: [u8 player_id]
	Message encode_welcome(uint8_t player_id);
	std::optional<uint8_t> decode_welcome(const Message &message);

	// Reject: [u8 RejectReason]
	Message encode_reject(RejectReason reason);
	std::optional<RejectReason> decode_reject(const Message &message);

	// Command: [u8 CommandType][u8 arg]
	Message encode_command(sim::CommandType type, uint8_t arg);
	std::optional<ClientCommand> decode_command(const Message &message);

	// Ping: no payload
	Message encode_ping();
	bool is_ping(const Message &message);

	// Snapshot: the PlayerView fields in declaration order (see codec.cpp).
	Message encode_snapshot(const sim::PlayerView &view);
	std::optional<sim::PlayerView> decode_snapshot(const Message &message);
}
