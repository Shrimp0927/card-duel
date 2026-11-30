#pragma once
#include <array>
#include "common.hpp"
#include "../render/card.hpp"
#include "../render/table.hpp"

namespace Pages
{
	struct GameComponents
	{
		std::array<Render::Card, 3> deck_cards;
		std::array<Render::Card, 2> player_cards;
		std::array<Render::Card, 2> opponent_cards;
	};

	void DealGameScreen(GameComponents &components);
	void DrawGameScreen(GameComponents &components);
};
