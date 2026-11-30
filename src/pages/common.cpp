#include "common.hpp"

void Pages::DrawBackground()
{
	const raylib::Color bg_top = {24, 28, 48, 255};
	const raylib::Color bg_bottom = {58, 36, 82, 255};

	raylib::DrawRectangleGradientV(0, 0, raylib::GetScreenWidth(), raylib::GetScreenHeight(), bg_top, bg_bottom);
};

bool Pages::DrawButton(const char *label, raylib::Rectangle bounds)
{
	const raylib::Color button_idle = {70, 90, 160, 255};
	const raylib::Color button_hover = {100, 125, 210, 255};
	const raylib::Color button_border = {220, 225, 245, 255};
	const raylib::Color text_color = {245, 245, 245, 255};

	const int font_size = 30;
	const int label_width = raylib::MeasureText(label, font_size);

	const bool hovered = raylib::CheckCollisionPointRec(raylib::GetMousePosition(), bounds);
	const bool pressed = hovered && raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_LEFT);

	raylib::DrawRectangleRec(bounds, hovered ? button_hover : button_idle);
	raylib::DrawRectangleLinesEx(bounds, 2.0f, button_border);
	raylib::DrawText(
		label,
		static_cast<int>(bounds.x + (bounds.width - label_width) / 2.0f),
		static_cast<int>(bounds.y + (bounds.height - font_size) / 2.0f),
		font_size,
		text_color);

	return pressed;
};
