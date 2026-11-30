#include "game.hpp"

namespace
{
	const float card_gap = 14.0f;
	const float row_margin = 75.0f;
	const float deal_interval = 0.18f;
	const float flip_wait = 0.45f;

	raylib::Vector2 DeckPosition()
	{
		return {raylib::GetScreenWidth() - 70.0f, 75.0f};
	};

	raylib::Vector2 RowPosition(float row_y, size_t index, size_t count)
	{
		const float step = Render::Card::width + card_gap;
		const float row_width = count * Render::Card::width + (count - 1) * card_gap;
		const float first_x = (raylib::GetScreenWidth() - row_width) / 2.0f + Render::Card::width / 2.0f;

		return {first_x + index * step, row_y};
	};

	float RestRotation()
	{
		return static_cast<float>(raylib::GetRandomValue(-4, 4));
	};
};

void Pages::DealGameScreen(GameComponents &components)
{
	const raylib::Color player_accent = {40, 70, 150, 255};
	const raylib::Vector2 deck_position = DeckPosition();
	const float player_row_y = raylib::GetScreenHeight() - row_margin;
	const float opponent_row_y = row_margin;

	for (size_t i = 0; i < components.deck_cards.size(); ++i)
	{
		const float offset = i * 2.0f;
		components.deck_cards[i].place({deck_position.x - offset, deck_position.y - offset}, 0.0f, false);
	};

	for (size_t i = 0; i < components.player_cards.size(); ++i)
	{
		const float delay = deal_interval * (2 * i);
		Render::Card &card = components.player_cards[i];
		card.set_face(static_cast<uint8_t>(raylib::GetRandomValue(1, 10)), player_accent);
		card.place(deck_position, 0.0f, false);
		card.move_to(RowPosition(player_row_y, i, components.player_cards.size()), RestRotation(), delay);
		card.flip_to(true, delay + flip_wait);
	};

	for (size_t i = 0; i < components.opponent_cards.size(); ++i)
	{
		const float delay = deal_interval * (2 * i + 1);
		Render::Card &card = components.opponent_cards[i];
		card.place(deck_position, 0.0f, false);
		card.move_to(RowPosition(opponent_row_y, i, components.opponent_cards.size()), RestRotation(), delay);
	};
};

void Pages::DrawGameScreen(GameComponents &components)
{
	const raylib::Color hint_color = {220, 230, 220, 140};
	const float delta_time = raylib::GetFrameTime();
	const raylib::Vector2 mouse = raylib::GetMousePosition();
	const bool pressed_mouse = raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_LEFT);
	const bool pressed_deck = pressed_mouse && components.deck_cards.back().contains(mouse);

	if (pressed_deck)
	{
		Pages::DealGameScreen(components);
	};

	for (Render::Card &card : components.player_cards)
	{
		card.lift_to(card.contains(mouse));
	};

	for (Render::Card &card : components.deck_cards) card.update(delta_time);
	for (Render::Card &card : components.opponent_cards) card.update(delta_time);
	for (Render::Card &card : components.player_cards) card.update(delta_time);

	Render::DrawTable();
	for (const Render::Card &card : components.deck_cards) card.draw();
	for (const Render::Card &card : components.opponent_cards) card.draw();
	for (const Render::Card &card : components.player_cards) card.draw();
	raylib::DrawText("Esc: menu   Click deck: deal", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
};
