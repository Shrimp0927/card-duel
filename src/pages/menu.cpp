#include "menu.hpp"

Pages::MenuResult Pages::DrawMenuScreen()
{
	const raylib::Color bg_top = {24, 28, 48, 255};
	const raylib::Color bg_bottom = {58, 36, 82, 255};
	const raylib::Color button_idle = {70, 90, 160, 255};
	const raylib::Color button_hover = {100, 125, 210, 255};
	const raylib::Color button_border = {220, 225, 245, 255};
	const raylib::Color text_color = {245, 245, 245, 255};

	const int screen_width = raylib::GetScreenWidth();
	const int screen_height = raylib::GetScreenHeight();

	const float button_width = 200.0f;
	const float button_height = 60.0f;
	const raylib::Rectangle play_button = {
		(screen_width - button_width) / 2.0f,
		(screen_height - button_height) / 2.0f,
		button_width,
		button_height,
	};
	const bool hovered_play_button = raylib::CheckCollisionPointRec(raylib::GetMousePosition(), play_button);
	const bool pressed_play_button = hovered_play_button && raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_LEFT);

	const char *label = "Play";
	const int font_size = 30;
	const int label_width = raylib::MeasureText(label, font_size);

	// Background
	raylib::DrawRectangleGradientV(0, 0, screen_width, screen_height, bg_top, bg_bottom);

	// Play button
	raylib::DrawRectangleRec(play_button, hovered_play_button ? button_hover : button_idle);
	raylib::DrawRectangleLinesEx(play_button, 2.0f, button_border);
	raylib::DrawText(
		label,
		static_cast<int>(play_button.x + (play_button.width - label_width) / 2.0f),
		static_cast<int>(play_button.y + (play_button.height - font_size) / 2.0f),
		font_size,
		text_color);

	if (pressed_play_button)
	{
		return MenuResult::PLAY;
	};

	return MenuResult::NONE;
};
