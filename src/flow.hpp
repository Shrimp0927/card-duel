#pragma once
#include <cstdint>
#include "sim/core.hpp"
#include "render.hpp"
#include "pages/menu.hpp"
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

class Flow
{
private:
	ClientState client_state = ClientState::LOADING;
	const uint16_t window_height = 400;
	const uint16_t window_width = 650;
	const int target_fps = 144;

	SimLoop sim;
	Renderer renderer;

	void enter_state(ClientState next);
	void draw_frame();

public:
	Flow();
	~Flow();
	void run();
};
