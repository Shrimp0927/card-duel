#include "flow.hpp"

Flow::Flow()
{
	raylib::InitWindow(this->window_width, this->window_height, "g");
	raylib::SetExitKey(raylib::KEY_NULL);
	raylib::SetTargetFPS(this->target_fps);
};

Flow::~Flow()
{
	this->sim.stop();
	raylib::CloseWindow();
};

void Flow::run()
{
	while (!raylib::WindowShouldClose())
	{
		if (this->client_state == ClientState::INGAME && raylib::IsKeyPressed(raylib::KEY_ESCAPE))
		{
			this->enter_state(ClientState::MENU);
		}

		raylib::BeginDrawing();
		this->draw_frame();
		raylib::EndDrawing();
	}
}

void Flow::enter_state(ClientState next)
{
	if (next == this->client_state) return;

	if (this->client_state == ClientState::INGAME) this->sim.stop();
	if (next == ClientState::INGAME) this->sim.start();

	this->client_state = next;
}

void Flow::draw_frame()
{
	switch (this->client_state)
	{
	case ClientState::LOADING:
		raylib::ClearBackground({0, 0, 0, 255});
		this->enter_state(ClientState::MENU);
		break;
	case ClientState::MENU:
		if (Pages::DrawMenuScreen() == Pages::MenuResult::PLAY) this->enter_state(ClientState::INGAME);
		break;
	case ClientState::INGAME:
		this->renderer.draw();
		break;
	}
}
