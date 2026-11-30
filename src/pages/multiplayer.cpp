#include "multiplayer.hpp"

Pages::MultiPlayerResult Pages::DrawMultiPlayerScreen(const HostStatus &host)
{
	const raylib::Rectangle back_button = {
		20.0f,
		20.0f,
		120.0f,
		50.0f,
	};

	const float host_button_width = 260.0f;
	const float host_button_height = 60.0f;
	const raylib::Rectangle host_button = {
		(raylib::GetScreenWidth() - host_button_width) / 2.0f,
		(raylib::GetScreenHeight() - host_button_height) / 2.0f,
		host_button_width,
		host_button_height,
	};

	Pages::DrawBackground();
	const bool pressed_back_button = Pages::DrawButton("Back", back_button);
	const bool pressed_host_button = Pages::DrawButton(host.running ? "Stop Server" : "Host Server", host_button);

	// Status line under the button.
	const int font_size = 20;
	const char *status = nullptr;
	raylib::Color status_color = {200, 205, 225, 255};
	if (host.running)
	{
		status = raylib::TextFormat("Hosting on port %d, waiting for 2 players", host.port);
		status_color = {140, 220, 150, 255};
	}
	else if (!host.message.empty())
	{
		status = host.message.c_str();
		status_color = {235, 170, 120, 255};
	}
	if (status)
	{
		const int width = raylib::MeasureText(status, font_size);
		raylib::DrawText(
			status,
			(raylib::GetScreenWidth() - width) / 2,
			static_cast<int>(host_button.y + host_button.height + 20.0f),
			font_size,
			status_color);
	}

	if (pressed_back_button)
	{
		return MultiPlayerResult::BACK;
	};

	if (pressed_host_button)
	{
		return host.running ? MultiPlayerResult::STOP_HOST : MultiPlayerResult::HOST;
	};

	return MultiPlayerResult::NONE;
};
