#pragma once
namespace raylib
{
#include "raylib.h"
}

namespace Render
{
	// The menus' backdrop: a casino stage with a wrestling ring on the felt, where a cartoon red
	// card and black card grapple. Drawn entirely in code, sized to the window; `time` (seconds)
	// drives the animation.
	void DrawCasinoScene(float time);
};
