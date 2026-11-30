#include "flow.hpp"

Flow::Flow()
{
	raylib::SetConfigFlags(raylib::FLAG_MSAA_4X_HINT);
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
	while (!this->should_quit && !raylib::WindowShouldClose())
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
	if (next == ClientState::INGAME)
	{
		this->sim.start();
		Pages::DealGameScreen(this->game_components);
	}
	if (next == ClientState::MENU) this->menu_page = MenuPage::MAIN;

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
		switch (this->menu_page)
		{
		case MenuPage::MAIN:
		{
			const Pages::MenuResult result = Pages::DrawMenuScreen();
			if (result == Pages::MenuResult::SINGLEPLAYER) this->menu_page = MenuPage::SINGLEPLAYER;
			if (result == Pages::MenuResult::MULTIPLAYER) this->menu_page = MenuPage::MULTIPLAYER;
			if (result == Pages::MenuResult::QUIT) this->should_quit = true;
			break;
		}
		case MenuPage::SINGLEPLAYER:
		{
			const Pages::SinglePlayerResult result = Pages::DrawSinglePlayerScreen();
			if (result == Pages::SinglePlayerResult::BACK) this->menu_page = MenuPage::MAIN;
			if (result == Pages::SinglePlayerResult::START) this->enter_state(ClientState::INGAME);
			break;
		}
		case MenuPage::MULTIPLAYER:
			if (Pages::DrawMultiPlayerScreen() == Pages::MultiPlayerResult::BACK) this->menu_page = MenuPage::MAIN;
			break;
		}
		break;
	case ClientState::INGAME:
		Pages::DrawGameScreen(this->game_components);
		break;
	}
}
