#pragma once
#include <cstdint>
namespace raylib
{
#include "raylib.h"
}

namespace Pages
{
	enum class MenuResult : uint8_t
	{
		NONE,
		PLAY,
	};


	MenuResult DrawMenuScreen();
};
