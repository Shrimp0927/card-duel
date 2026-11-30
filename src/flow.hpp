#pragma once
#include <cstdint>
#include "server_process.hpp"
#include "sim/core.hpp"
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

	SimLoop sim;
	Pages::GameComponents game_components;

	// The server this client hosts from the multiplayer page. It keeps running when you leave
	// that page, until you press Stop Server or quit the game.
	static constexpr uint16_t host_port = 7777;
	ServerProcess hosted_server;

	void enter_state(ClientState next);
	void draw_frame();
	void on_resize();

public:
	Flow();
	~Flow();
	void run();
};
