#pragma once
#include <cstdint>
#include <memory>
#include "net/address.hpp"
#include "server_process.hpp"
#include "sim/core.hpp"
#include "session/game_session.hpp"
#include "pages/menu.hpp"
#include "pages/singleplayer.hpp"
#include "pages/multiplayer.hpp"
#include "pages/game.hpp"
namespace raylib
{
#include "raylib.h"
}

enum class ClientState : uint8_t
{
	LOADING,
	MENU,
	INGAME,
};

enum class MenuPage : uint8_t
{
	MAIN,
	SINGLEPLAYER,
	MULTIPLAYER,
};

class Flow
{
private:
	ClientState client_state = ClientState::LOADING;
	MenuPage menu_page = MenuPage::MAIN;
	bool should_quit = false;
	const uint16_t window_height = 400;
	const uint16_t window_width = 650;
	const int target_fps = 144;

	// Which game INGAME plays; set before entering it.
	enum class GameMode : uint8_t
	{
		SINGLE, // against the sim's timer, in this process
		REMOTE, // on a server: the one this client hosts (Launch) or another (Join)
	};
	GameMode game_mode = GameMode::SINGLE;
	net::Address remote_address = {"127.0.0.1", net::DEFAULT_PORT}; // REMOTE: where to connect

	SimLoop sim; // single player only
	// What the game page plays through while INGAME: a LocalSession over `sim`, or a
	// RemoteSession connected to `remote_address`. Null outside INGAME.
	std::unique_ptr<GameSession> session;
	Pages::GameComponents game_components;

	// The server this client hosts from the multiplayer page. It keeps running when you leave
	// that page, until you press Stop Server or quit the game.
	ServerProcess hosted_server;
	Pages::MultiPlayerComponents multiplayer_components;

	void enter_state(ClientState next);
	void draw_frame();
	void on_resize();

public:
	Flow();
	~Flow();
	void run();
};
