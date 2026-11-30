#include "menu.hpp"

Pages::MenuResult Pages::DrawMenuScreen()
{
	const int screen_width = raylib::GetScreenWidth();
	const int screen_height = raylib::GetScreenHeight();

	const int button_count = 3;
	const float button_width = 280.0f;
	const float button_height = 60.0f;
	const float button_gap = 20.0f;
	const float button_x = (screen_width - button_width) / 2.0f;
	const float button_y = (screen_height - (button_count * button_height + (button_count - 1) * button_gap)) / 2.0f;

	const raylib::Rectangle singleplayer_button = {
		button_x,
		button_y,
		button_width,
		button_height,
	};
	const raylib::Rectangle multiplayer_button = {
		button_x,
		button_y + (button_height + button_gap),
		button_width,
		button_height,
	};
	const raylib::Rectangle quit_button = {
		button_x,
		button_y + 2.0f * (button_height + button_gap),
		button_width,
		button_height,
	};

	Pages::DrawBackground();
	const bool pressed_singleplayer_button = Pages::DrawButton("SinglePlayer", singleplayer_button);
	const bool pressed_multiplayer_button = Pages::DrawButton("MultiPlayer", multiplayer_button);
	const bool pressed_quit_button = Pages::DrawButton("Quit Game", quit_button);

	if (pressed_singleplayer_button)
	{
		return MenuResult::SINGLEPLAYER;
	};

	if (pressed_multiplayer_button)
	{
		return MenuResult::MULTIPLAYER;
	};

	if (pressed_quit_button)
	{
		return MenuResult::QUIT;
	};

	return MenuResult::NONE;
};
