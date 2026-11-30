#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include "../sim/command.hpp"
#include "../sim/core.hpp"

// What the game page plays through. The page doesn't know whether the sim runs in this
// process (single player) or on a server (multiplayer): it reads views and sends commands.
class GameSession
{
public:
	enum class Status : uint8_t
	{
		CONNECTING, // multiplayer: reaching the server
		WAITING,    // multiplayer: joined, waiting for the other player
		PLAYING,    // views are arriving
		ENDED,      // multiplayer: the connection is closed; see message()
	};

	virtual ~GameSession() = default;

	virtual Status status() const = 0;
	// Why the session ended (or was refused). Empty if there's nothing to say.
	virtual std::string message() const = 0;
	// Which seat this client plays. Views and round results are indexed by seat.
	virtual uint8_t player() const = 0;
	// The latest view, or nullopt before the first one arrives.
	virtual std::optional<sim::PlayerView> view() const = 0;
	virtual const sim::CardTable &cards() const = 0;
	// Ask for an action. The sim decides whether it's legal.
	virtual void submit(sim::CommandType type, uint8_t arg) = 0;
};
