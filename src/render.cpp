#include "render.hpp"
namespace raylib
{
#include "raylib.h"
}

void Renderer::draw() const
{
	raylib::ClearBackground({18, 20, 30, 255});
}
