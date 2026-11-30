#include "multiplayer.hpp"

#include <cstddef>
#include <string>

namespace
{
	const raylib::Color text_color = {245, 245, 245, 255};
	const raylib::Color dim_color = {170, 175, 200, 255};
	const raylib::Color good_color = {140, 220, 150, 255};
	const raylib::Color bad_color = {235, 170, 120, 255};

	constexpr std::size_t max_address_length = 64;

	// Enough for host names, IPv4, IPv6 (with brackets) and a port.
	bool allowed_in_address(int c)
	{
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
			c == '.' || c == ':' || c == '-' || c == '[' || c == ']' || c == '_';
	}

	void append(std::string &address, const char *text)
	{
		for (; text && *text && address.size() < max_address_length; ++text)
			if (allowed_in_address(static_cast<unsigned char>(*text))) address.push_back(*text);
	}

	void DrawCenteredText(const char *text, float y, int font_size, raylib::Color color)
	{
		const int width = raylib::MeasureText(text, font_size);
		raylib::DrawText(text, (raylib::GetScreenWidth() - width) / 2, static_cast<int>(y), font_size, color);
	}

	// A one-line text box. Returns true when Enter is pressed while it has focus.
	bool AddressBox(Pages::MultiPlayerComponents &components, raylib::Rectangle bounds)
	{
		const raylib::Vector2 mouse = raylib::GetMousePosition();
		if (raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_LEFT))
			components.editing = raylib::CheckCollisionPointRec(mouse, bounds);

		// Always drain typed characters, so keys pressed while unfocused don't pour in on focus.
		const std::size_t before = components.address.size();
		for (int c = raylib::GetCharPressed(); c != 0; c = raylib::GetCharPressed())
			if (components.editing && allowed_in_address(c) && components.address.size() < max_address_length)
				components.address.push_back(static_cast<char>(c));

		bool submitted = false;
		bool edited = components.address.size() != before;
		if (components.editing)
		{
			const bool backspace = raylib::IsKeyPressed(raylib::KEY_BACKSPACE) || raylib::IsKeyPressedRepeat(raylib::KEY_BACKSPACE);
			if (backspace && !components.address.empty())
			{
				components.address.pop_back();
				edited = true;
			}
			const bool control = raylib::IsKeyDown(raylib::KEY_LEFT_CONTROL) || raylib::IsKeyDown(raylib::KEY_RIGHT_CONTROL);
			if (control && raylib::IsKeyPressed(raylib::KEY_V))
			{
				append(components.address, raylib::GetClipboardText());
				edited = true;
			}
			submitted = raylib::IsKeyPressed(raylib::KEY_ENTER) || raylib::IsKeyPressed(raylib::KEY_KP_ENTER);
		}
		if (edited) components.join_error.clear();

		const raylib::Color fill = {30, 34, 60, 255};
		const raylib::Color border = components.editing ? raylib::Color{220, 225, 245, 255} : raylib::Color{110, 120, 170, 255};
		raylib::DrawRectangleRec(bounds, fill);
		raylib::DrawRectangleLinesEx(bounds, 2.0f, border);
		if (raylib::CheckCollisionPointRec(mouse, bounds)) raylib::SetMouseCursor(raylib::MOUSE_CURSOR_IBEAM);
		else raylib::SetMouseCursor(raylib::MOUSE_CURSOR_DEFAULT);

		const int font_size = 20;
		const float padding = 10.0f;
		const int text_y = static_cast<int>(bounds.y + (bounds.height - font_size) / 2.0f);
		const float room = bounds.width - 2.0f * padding - 12.0f;

		if (components.address.empty() && !components.editing)
		{
			raylib::DrawText("address, e.g. 192.168.1.20", static_cast<int>(bounds.x + padding), text_y, font_size, dim_color);
			return submitted;
		}

		// Show the end of the text if it's wider than the box (that's where you type).
		std::size_t start = 0;
		while (start < components.address.size() &&
			raylib::MeasureText(components.address.c_str() + start, font_size) > room)
			++start;
		const char *shown = components.address.c_str() + start;
		raylib::DrawText(shown, static_cast<int>(bounds.x + padding), text_y, font_size, text_color);

		const bool cursor_on = static_cast<int>(raylib::GetTime() * 2.0) % 2 == 0;
		if (components.editing && cursor_on)
		{
			const int x = static_cast<int>(bounds.x + padding) + raylib::MeasureText(shown, font_size) + 2;
			raylib::DrawRectangle(x, text_y, 2, font_size, text_color);
		}
		return submitted;
	}
}

Pages::MultiPlayerResult Pages::DrawMultiPlayerScreen(MultiPlayerComponents &components, const HostStatus &host)
{
	const raylib::Rectangle back_button = {
		20.0f,
		20.0f,
		120.0f,
		50.0f,
	};

	// Two sections, stacked around the middle of the window: host (Launch, Host/Stop, status)
	// and join (address box + Join).
	const float screen_width = static_cast<float>(raylib::GetScreenWidth());
	const float top = raylib::GetScreenHeight() / 2.0f - 110.0f;
	const float button_width = 260.0f;
	const float button_height = 50.0f;
	const float button_x = (screen_width - button_width) / 2.0f;

	const raylib::Rectangle launch_button = {button_x, top, button_width, button_height};
	const raylib::Rectangle host_button = {button_x, top + 60.0f, button_width, button_height};
	const float status_y = top + 120.0f;

	const float join_y = top + 170.0f;
	const float join_button_width = 120.0f;
	const float box_width = 330.0f;
	const float gap = 10.0f;
	const float join_x = (screen_width - box_width - gap - join_button_width) / 2.0f;
	const raylib::Rectangle address_box = {join_x, join_y, box_width, button_height};
	const raylib::Rectangle join_button = {join_x + box_width + gap, join_y, join_button_width, button_height};

	Pages::DrawBackground();
	const bool pressed_back_button = Pages::DrawButton("Back", back_button);
	// Launch appears above Host once the server is up.
	const bool pressed_launch_button = host.running && Pages::DrawButton("Launch", launch_button);
	const bool pressed_host_button = Pages::DrawButton(host.running ? "Stop Server" : "Host Server", host_button);

	if (host.running)
		DrawCenteredText(raylib::TextFormat("Hosting on port %d, waiting for 2 players", host.port), status_y, 20, good_color);
	else if (!host.message.empty())
		DrawCenteredText(host.message.c_str(), status_y, 20, bad_color);

	const bool entered = AddressBox(components, address_box);
	const bool pressed_join_button = Pages::DrawButton("Join", join_button);
	if (!components.join_error.empty())
		DrawCenteredText(components.join_error.c_str(), join_y + button_height + 10.0f, 10, bad_color);

	// The box sets an I-beam cursor while hovered; don't carry it onto the next screen.
	const bool leaving = pressed_back_button || pressed_launch_button || entered || pressed_join_button;
	if (leaving) raylib::SetMouseCursor(raylib::MOUSE_CURSOR_DEFAULT);

	if (pressed_back_button)
	{
		return MultiPlayerResult::BACK;
	};

	if (pressed_launch_button)
	{
		return MultiPlayerResult::LAUNCH;
	};

	if (pressed_host_button)
	{
		return host.running ? MultiPlayerResult::STOP_HOST : MultiPlayerResult::HOST;
	};

	if (entered || pressed_join_button)
	{
		components.editing = false;
		return MultiPlayerResult::JOIN;
	};

	return MultiPlayerResult::NONE;
};
