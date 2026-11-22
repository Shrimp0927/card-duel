#pragma once
#include <cstdint>

namespace sim
{
	enum class CommandType : uint8_t
	{
		PlayCard = 1, 
		EndTurn = 2,
		RevealCard = 3,
		DrawReplace = 4,
	};

	struct Command
	{
		uint8_t player_id;
		CommandType type;
		uint8_t arg;
	};

};
