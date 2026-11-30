#pragma once
#include <cstdint>

namespace sim
{
	// One player input, as plain data so it can come from the local UI, the network or an AI
	// and be queued for the sim thread. Each type maps to one SimState action.
	enum class CommandType : uint8_t
	{
		PickClass = 1,      // arg: COLOR
		AnnounceCard = 2,   // arg: hand index
		SwapCard = 3,       // arg: hand index
		SelectCard = 4,     // arg: hand index
		ClearSelection = 5, // arg: unused
	};

	struct Command
	{
		uint8_t player_id;
		CommandType type;
		uint8_t arg;
	};
};
