#include "table.hpp"

void Render::DrawTable()
{
	const raylib::Color felt_edge = {12, 58, 40, 255};
	const raylib::Color felt_center = {30, 110, 72, 255};
	const raylib::Color line_color = {220, 200, 120, 90};

	const float screen_width = static_cast<float>(raylib::GetScreenWidth());
	const float screen_height = static_cast<float>(raylib::GetScreenHeight());
	const float margin = 14.0f;
	const raylib::Vector2 center = {screen_width / 2.0f, screen_height / 2.0f};
	const raylib::Rectangle border = {
		margin,
		margin,
		screen_width - 2.0f * margin,
		screen_height - 2.0f * margin,
	};

	raylib::ClearBackground(felt_edge);
	raylib::DrawCircleGradient(center, screen_width * 0.6f, felt_center, felt_edge);
	raylib::DrawRectangleRoundedLinesEx(border, 0.12f, 12, 2.0f, line_color);
};
