#include "flow.hpp"
#include "session/local_session.hpp"
#include "session/remote_session.hpp"

Flow::Flow()
{
	raylib::SetConfigFlags(raylib::FLAG_MSAA_4X_HINT | raylib::FLAG_WINDOW_RESIZABLE);
	raylib::InitWindow(this->window_width, this->window_height, "Card Duel");
	// The pages are laid out for at least the default size; let the window grow, not shrink.
	raylib::SetWindowMinSize(this->window_width, this->window_height);
	raylib::SetExitKey(raylib::KEY_NULL);
	raylib::SetTargetFPS(this->target_fps);
};

Flow::~Flow()
{
	this->session.reset(); // before the sim it may refer to, and before the server it talks to
	this->sim.stop();
	this->hosted_server.stop();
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

		if (raylib::IsWindowResized()) this->on_resize();

		raylib::BeginDrawing();
		this->draw_frame();
		raylib::EndDrawing();
	}
}

void Flow::on_resize()
{
	// Menu pages lay themselves out from the window size every frame. The game page animates
	// cards toward stored targets, so it has to be told to recompute them.
	if (this->client_state == ClientState::INGAME) Pages::RelayoutGameScreen(this->game_components);
}

void Flow::enter_state(ClientState next)
{
	if (next == this->client_state) return;

	if (this->client_state == ClientState::INGAME)
	{
		// Closing a RemoteSession disconnects; the server then ends that match.
		this->session.reset();
		this->sim.stop();
	}
	if (next == ClientState::INGAME)
	{
		if (this->game_mode == GameMode::SINGLE)
		{
			this->sim.start();
			// Single player: the other seat only picks a class; the sim's timer announces and
			// plays for it.
			const uint8_t opponent = sim::MAX_PLAYERS - 1 - Pages::LOCAL_PLAYER;
			const auto opponent_class = static_cast<uint8_t>(raylib::GetRandomValue(0, 1));
			this->sim.submit({opponent, sim::CommandType::PickClass, opponent_class});
			this->session = std::make_unique<LocalSession>(this->sim, Pages::LOCAL_PLAYER);
		}
		else
		{
			// Connects in the background; the game page shows progress until the match starts.
			this->session = std::make_unique<RemoteSession>(this->remote_address.host, this->remote_address.port);
		}
		Pages::DealGameScreen(this->game_components);
	}
	if (next == ClientState::MENU)
		this->menu_page = this->game_mode == GameMode::REMOTE ? MenuPage::MULTIPLAYER : MenuPage::MAIN;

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
			if (result == Pages::SinglePlayerResult::START)
			{
				this->game_mode = GameMode::SINGLE;
				this->enter_state(ClientState::INGAME);
			}
			break;
		}
		case MenuPage::MULTIPLAYER:
		{
			Pages::HostStatus host;
			host.running = this->hosted_server.poll() == ServerProcess::Status::RUNNING;
			host.port = this->hosted_server.port();
			host.message = this->hosted_server.error();

			const Pages::MultiPlayerResult result = Pages::DrawMultiPlayerScreen(this->multiplayer_components, host);
			if (result == Pages::MultiPlayerResult::BACK) this->menu_page = MenuPage::MAIN;
			if (result == Pages::MultiPlayerResult::LAUNCH)
			{
				this->game_mode = GameMode::REMOTE;
				this->remote_address = {"127.0.0.1", this->hosted_server.port()};
				this->enter_state(ClientState::INGAME);
			}
			if (result == Pages::MultiPlayerResult::JOIN)
			{
				// Connection problems (nobody there, server full) show on the game page; here we
				// only catch addresses that can't be right.
				const std::optional<net::Address> address = net::parse_address(this->multiplayer_components.address);
				if (!address)
				{
					this->multiplayer_components.join_error = "Enter an address like 192.168.1.20 or 192.168.1.20:7777";
				}
				else
				{
					this->game_mode = GameMode::REMOTE;
					this->remote_address = *address;
					this->enter_state(ClientState::INGAME);
				}
			}
			if (result == Pages::MultiPlayerResult::HOST) this->hosted_server.start(net::DEFAULT_PORT);
			if (result == Pages::MultiPlayerResult::STOP_HOST) this->hosted_server.stop();
			break;
		}
		}
		break;
	case ClientState::INGAME:
		Pages::DrawGameScreen(this->game_components, *this->session);
		break;
	}
}
