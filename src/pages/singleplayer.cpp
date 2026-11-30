#include "singleplayer.hpp"

Pages::SinglePlayerResult Pages::DrawSinglePlayerScreen()
{
	const raylib::Rectangle back_button = {
		20.0f,
		20.0f,
		120.0f,
		50.0f,
	};

	const float start_button_width = 200.0f;
	const float start_button_height = 60.0f;
	const raylib::Rectangle start_button = {
		(raylib::GetScreenWidth() - start_button_width) / 2.0f,
		(raylib::GetScreenHeight() - start_button_height) / 2.0f,
		start_button_width,
		start_button_height,
	};

	Pages::DrawBackground();
	const bool pressed_back_button = Pages::DrawButton("Back", back_button);
	const bool pressed_start_button = Pages::DrawButton("Start", start_button);

	if (pressed_back_button)
	{
		return SinglePlayerResult::BACK;
	};

	if (pressed_start_button)
	{
		return SinglePlayerResult::START;
	};

	return SinglePlayerResult::NONE;
};
