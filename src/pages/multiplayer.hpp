#pragma once
#include <cstdint>
#include "common.hpp"

namespace Pages
{
	enum class MultiPlayerResult : uint8_t
	{
		NONE,
		BACK,
	};

	MultiPlayerResult DrawMultiPlayerScreen();
};
