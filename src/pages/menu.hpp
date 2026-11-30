#pragma once
#include <cstdint>
#include "common.hpp"

namespace Pages
{
	enum class MenuResult : uint8_t
	{
		NONE,
		SINGLEPLAYER,
		MULTIPLAYER,
		QUIT,
	};

	MenuResult DrawMenuScreen();
};
