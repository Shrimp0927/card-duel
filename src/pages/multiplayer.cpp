#include "multiplayer.hpp"

Pages::MultiPlayerResult Pages::DrawMultiPlayerScreen()
{
	const raylib::Rectangle back_button = {
		20.0f,
		20.0f,
		120.0f,
		50.0f,
	};

	Pages::DrawBackground();
	const bool pressed_back_button = Pages::DrawButton("Back", back_button);

	if (pressed_back_button)
	{
		return MultiPlayerResult::BACK;
	};

	return MultiPlayerResult::NONE;
};
