#pragma once
#include <cstdint>
#include "common.hpp"

namespace Pages
{
	enum class SinglePlayerResult : uint8_t
	{
		NONE,
		BACK,
		START,
	};

	SinglePlayerResult DrawSinglePlayerScreen();
};
