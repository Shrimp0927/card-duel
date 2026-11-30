#pragma once
namespace raylib
{
#include "raylib.h"
}

namespace Pages
{
	void DrawBackground();
	bool DrawButton(const char *label, raylib::Rectangle bounds);
};
