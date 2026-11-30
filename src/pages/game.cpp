#include <cstddef>
#include <optional>
#include <string>
#include "game.hpp"

// raylib's color macros collide with sim::COLOR::RED / BLACK; this page doesn't use them.
#undef RED
#undef BLACK

namespace
{
	constexpr uint8_t TICKS_PER_SECOND = 30;

	const float card_gap = 14.0f;
	const float opponent_row_y = 75.0f;
	// The play row sits at this fraction of the window height (215 px at the default 400).
	const float play_row_ratio = 0.54f;
	const float hand_row_margin = 80.0f;
	const float deal_interval = 0.12f;
	const float flip_wait = 0.3f;
	const float reveal_hold = 1.4f;
	const float return_time = 0.6f;
	const float pulse_time = 0.5f;
	const float notice_time = 2.5f;

	const raylib::Color text_color = {235, 240, 235, 255};
	const raylib::Color hint_color = {220, 230, 220, 140};
	const raylib::Color tag_color = {250, 215, 110, 255};
	const raylib::Color red_accent = {180, 35, 45, 255};
	const raylib::Color black_accent = {30, 30, 40, 255};

	raylib::Vector2 DeckPosition()
	{
		return {raylib::GetScreenWidth() - 70.0f, opponent_row_y};
	};

	float PlayRowY()
	{
		return raylib::GetScreenHeight() * play_row_ratio;
	};

	float HandRowY()
	{
		return raylib::GetScreenHeight() - hand_row_margin;
	};

	raylib::Vector2 RowPosition(float row_y, std::size_t index, std::size_t count)
	{
		const float step = Render::Card::width + card_gap;
		const float row_width = count * Render::Card::width + (count - 1) * card_gap;
		const float first_x = (raylib::GetScreenWidth() - row_width) / 2.0f + Render::Card::width / 2.0f;

		return {first_x + index * step, row_y};
	};

	float RestRotation()
	{
		return static_cast<float>(raylib::GetRandomValue(-3, 3));
	};

	const char *ColorName(sim::COLOR color)
	{
		return color == sim::COLOR::RED ? "Red" : "Black";
	};

	void SetFace(Render::Card &card, const sim::CardTable &cards, uint8_t id)
	{
		const sim::Card &card_data = cards[id];
		const raylib::Color accent = card_data.color == sim::COLOR::RED ? red_accent : black_accent;
		const char *corner = "";

		switch (card_data.effect)
		{
		case sim::EFFECT::ATTACK: corner = "ATK"; break;
		case sim::EFFECT::PURE_ATTACK: corner = "PURE"; break;
		case sim::EFFECT::DEFEND: corner = "DEF"; break;
		case sim::EFFECT::DISABLE: corner = "DIS"; break;
		case sim::EFFECT::HEAL: corner = "HEAL"; break;
		};

		const std::string center = card_data.effect == sim::EFFECT::DISABLE ? "X" : std::to_string(card_data.value);
		card.set_face(corner, center, accent);
	};

	// Selected cards (slots below view.selected) sit in the play row, the rest in the hand row.
	raylib::Vector2 SlotPosition(uint8_t slot, uint8_t selected)
	{
		if (slot < selected) return RowPosition(PlayRowY(), slot, sim::PLAY_SIZE);
		return RowPosition(HandRowY(), slot - selected, sim::HAND_SIZE - selected);
	};

	void SyncHand(Pages::GameComponents &components, const sim::PlayerView &view, const sim::CardTable &cards)
	{
		if (view.phase == sim::PHASE::CLASS) return;
		if (view.hand == components.hand_ids && view.selected == components.laid_out_selected) return;

		std::array<Render::Card, sim::HAND_SIZE> next_cards;
		std::array<bool, sim::HAND_SIZE> reused = {};
		const raylib::Vector2 deck_position = DeckPosition();
		uint8_t dealt = 0;

		for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot)
		{
			const uint8_t id = view.hand[slot];
			const raylib::Vector2 target = SlotPosition(slot, view.selected);
			bool found = false;

			for (uint8_t old = 0; old < sim::HAND_SIZE && !found; ++old)
			{
				if (reused[old] || components.hand_ids[old] != id) continue;
				reused[old] = true;
				found = true;
				next_cards[slot] = components.hand[old];
				next_cards[slot].move_to(target, slot < view.selected ? 0.0f : RestRotation(), 0.0f);
			}

			if (found) continue;

			const float delay = deal_interval * dealt++;
			Render::Card &card = next_cards[slot];
			SetFace(card, cards, id);
			card.place(deck_position, 0.0f, false);
			card.move_to(target, RestRotation(), delay);
			card.flip_to(true, delay + flip_wait);
		}

		components.hand = next_cards;
		components.hand_ids = view.hand;
		components.laid_out_selected = view.selected;
	};

	void ShowNotice(Pages::GameComponents &components, const std::string &text)
	{
		components.notice = text;
		components.notice_timer = notice_time;
	};

	// Runs before SyncHand, while the hand visuals still hold last round's cards, so your played
	// cards (including any the timer picked) can slide from where they were into the play row.
	void SyncReveal(Pages::GameComponents &components, const sim::PlayerView &view, const sim::CardTable &cards, uint8_t self)
	{
		const uint8_t opponent = sim::MAX_PLAYERS - 1 - self;
		const auto &mine = view.last_result.played[self];
		const auto &theirs = view.last_result.played[opponent];
		const raylib::Vector2 deck_position = DeckPosition();
		const uint16_t resolved_round = view.phase == sim::PHASE::OVER ? view.round : view.round - 1;

		if (mine[0] != sim::NO_CARD && resolved_round != components.shown_round)
		{
			components.shown_round = resolved_round;

			for (uint8_t i = 0; i < sim::PLAY_SIZE; ++i)
			{
				Render::Card &card = components.my_played[i];
				bool found = false;
				for (uint8_t slot = 0; slot < sim::HAND_SIZE && !found; ++slot)
				{
					if (components.hand_ids[slot] != mine[i]) continue;
					card = components.hand[slot];
					found = true;
				}
				if (!found)
				{
					SetFace(card, cards, mine[i]);
					card.place(deck_position, 0.0f, true);
				}
				card.lift_to(false);
				card.dim_to(false);
				card.move_to(RowPosition(PlayRowY(), i, sim::PLAY_SIZE), 0.0f, 0.0f);
			}
			components.my_played_visible = true;
			components.my_played_timer = reveal_hold;

			const uint8_t picked = components.last_seen_selected < sim::PLAY_SIZE ? components.last_seen_selected : sim::PLAY_SIZE;
			const uint8_t auto_picked = sim::PLAY_SIZE - picked;
			if (auto_picked > 0)
				ShowNotice(components, auto_picked == 1 ? "Time's up: 1 card played at random" : "Time's up: 2 cards played at random");

			for (uint8_t i = 0; i < sim::PLAY_SIZE; ++i)
			{
				Render::Card &card = components.opponent_cards[i];
				const float delay = deal_interval * i;
				SetFace(card, cards, theirs[i]);
				card.place(deck_position, 0.0f, false);
				card.move_to(RowPosition(opponent_row_y, i, sim::PLAY_SIZE), RestRotation(), delay);
				card.flip_to(true, delay + flip_wait);
			}

			components.announce_clicked = false;
		}

		if (view.phase == sim::PHASE::ROUND) components.last_seen_selected = view.selected;

		if (view.announced != components.pulsed_announced)
		{
			components.pulsed_announced = view.announced;
			if (view.announced != sim::NO_CARD)
			{
				components.announce_pulse = pulse_time;
				if (!components.announce_clicked) ShowNotice(components, "Time's up: a new card was announced at random");
			}
		}

		if (view.opponent_announced != components.opponent_announced_id)
		{
			components.opponent_announced_id = view.opponent_announced;
			if (view.opponent_announced != sim::NO_CARD)
			{
				Render::Card &card = components.opponent_announced;
				SetFace(card, cards, view.opponent_announced);
				card.place(deck_position, 0.0f, false);
				card.move_to({DeckPosition().x - 110.0f, opponent_row_y}, 0.0f, 0.0f);
				card.flip_to(true, flip_wait);
			}
		}
	};

	// Holds your played cards in the play row, then sends them face down back to the deck.
	void UpdateReveal(Pages::GameComponents &components, const sim::PlayerView &view, float delta_time)
	{
		if (!components.my_played_visible || view.phase == sim::PHASE::OVER) return;

		const bool was_holding = components.my_played_timer > 0.0f;
		components.my_played_timer -= delta_time;

		if (was_holding && components.my_played_timer <= 0.0f)
		{
			for (Render::Card &card : components.my_played)
			{
				card.move_to(DeckPosition(), 0.0f, 0.0f);
				card.flip_to(false, 0.0f);
			}
		}

		if (components.my_played_timer <= -return_time) components.my_played_visible = false;
	};

	void DrawCentered(const char *text, float y, int font_size, raylib::Color color)
	{
		const int width = raylib::MeasureText(text, font_size);
		raylib::DrawText(text, (raylib::GetScreenWidth() - width) / 2, static_cast<int>(y), font_size, color);
	};

	void DrawTag(const Render::Card &card, const char *text)
	{
		const raylib::Vector2 position = card.get_position();
		const int font_size = 10;
		const int width = raylib::MeasureText(text, font_size);
		raylib::DrawText(
			text,
			static_cast<int>(position.x - width / 2.0f),
			static_cast<int>(position.y - Render::Card::height / 2.0f - 24.0f),
			font_size,
			tag_color);
	};

	void DrawClassPicker(const sim::PlayerView &view, GameSession &session)
	{
		if (view.has_class)
		{
			DrawCentered("Waiting for opponent...", 190.0f, 20, text_color);
			return;
		}

		DrawCentered("Pick your class: your attacks of that color deal +1", 130.0f, 20, text_color);

		const float button_width = 150.0f;
		const float button_height = 55.0f;
		const float center_x = raylib::GetScreenWidth() / 2.0f;
		const raylib::Rectangle red_button = {center_x - button_width - 15.0f, 180.0f, button_width, button_height};
		const raylib::Rectangle black_button = {center_x + 15.0f, 180.0f, button_width, button_height};

		if (Pages::DrawButton("Red", red_button))
			session.submit(sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED));
		if (Pages::DrawButton("Black", black_button))
			session.submit(sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::BLACK));
	};

	void HandleHandInput(Pages::GameComponents &components, const sim::PlayerView &view, GameSession &session)
	{
		const raylib::Vector2 mouse = raylib::GetMousePosition();
		const bool left = raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_LEFT);
		const bool right = raylib::IsMouseButtonPressed(raylib::MOUSE_BUTTON_RIGHT);

		for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot)
		{
			Render::Card &card = components.hand[slot];
			const bool clickable = Pages::HandClick(components, view, session.player(), card.get_position(), true, true).has_value();
			card.lift_to(clickable && card.contains(mouse));
		}

		if (const std::optional<sim::Command> command = Pages::HandClick(components, view, session.player(), mouse, left, right))
		{
			if (command->type == sim::CommandType::AnnounceCard) components.announce_clicked = true;
			session.submit(command->type, command->arg);
		}

		if (view.selected > 0)
		{
			const raylib::Rectangle clear_button = {raylib::GetScreenWidth() - 140.0f, PlayRowY() - 20.0f, 110.0f, 40.0f};
			if (Pages::DrawButton("Clear", clear_button))
				session.submit(sim::CommandType::ClearSelection, 0);
		}
	};

	void DrawStatus(const sim::PlayerView &view, uint8_t self)
	{
		const uint8_t opponent = sim::MAX_PLAYERS - 1 - self;
		const sim::RoundResult &result = view.last_result;

		raylib::DrawText(raylib::TextFormat("Opponent  %d HP", view.opponent_hp), 30, 30, 16, text_color);
		raylib::DrawText(raylib::TextFormat("Class: %s", ColorName(view.opponent_color)), 30, 50, 10, hint_color);
		raylib::DrawText(raylib::TextFormat("You  %d HP", view.hp), 30, static_cast<int>(PlayRowY()) - 12, 16, text_color);
		raylib::DrawText(raylib::TextFormat("Class: %s", ColorName(view.color)), 30, static_cast<int>(PlayRowY()) + 8, 10, hint_color);

		if (view.opponent_announced != sim::NO_CARD) raylib::DrawText("Announced", static_cast<int>(DeckPosition().x - 136.0f), 20, 10, hint_color);

		if (result.played[self][0] != sim::NO_CARD)
		{
			DrawCentered(
				raylib::TextFormat(
					"Last round: you took %d, healed %d  |  opponent took %d, healed %d",
					result.damage[self], result.healed[self], result.damage[opponent], result.healed[opponent]),
				150.0f, 10, hint_color);
		}
	};

	void DrawRound(Pages::GameComponents &components, const sim::PlayerView &view, GameSession &session)
	{
		const int seconds_left = (view.steps_left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
		const int announce_steps_left = static_cast<int>(view.steps_left) - (sim::STEPS_PER_ROUND - sim::ANNOUNCE_STEPS);
		const char *hint = "";

		DrawCentered(raylib::TextFormat("Round %d   %ds", view.round, seconds_left), 125.0f, 16, text_color);

		if (view.announced == sim::NO_CARD)
		{
			const int announce_seconds = (announce_steps_left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
			hint = raylib::TextFormat("Click a NEW card to announce it (%ds, then random)", announce_seconds);
		}
		else if (view.selected < sim::PLAY_SIZE)
		{
			hint = view.swapped ? "Click cards to play (2)" : "Click cards to play (2)   Right-click: swap one card";
		}
		else
		{
			hint = "Locked in. Cards are revealed when the timer runs out";
		}

		HandleHandInput(components, view, session);
		raylib::DrawText(hint, 24, raylib::GetScreenHeight() - 32, 10, hint_color);
	};

	// Between rounds: the sim shows the last result and holds the next round for a moment.
	void DrawBreak(const sim::PlayerView &view)
	{
		const int seconds_left = (view.steps_left + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND;
		DrawCentered(raylib::TextFormat("Round %d starts in %ds", view.round, seconds_left), 125.0f, 16, tag_color);
		raylib::DrawText("Next round coming up", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
	};

	// Multiplayer, before the first view: connecting, waiting for the other player, or refused.
	void DrawWaitingScreen(GameSession::Status status, const std::string &message)
	{
		Pages::DrawBackground();
		switch (status)
		{
		case GameSession::Status::CONNECTING:
			DrawCentered("Connecting to the server...", 170.0f, 20, text_color);
			break;
		case GameSession::Status::WAITING:
		case GameSession::Status::PLAYING:
			DrawCentered("Waiting for another player to join...", 170.0f, 20, text_color);
			break;
		case GameSession::Status::ENDED:
			DrawCentered("Couldn't join the game", 150.0f, 20, tag_color);
			DrawCentered(message.c_str(), 185.0f, 10, text_color);
			break;
		}
		raylib::DrawText("Esc: menu", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
	};

	// Multiplayer, mid-game: the server or the other player went away. (At game over the
	// server closes the connection on purpose; the win/lose text already says it all.)
	void DrawConnectionLost(GameSession::Status status, const sim::PlayerView &view, const std::string &message)
	{
		if (status != GameSession::Status::ENDED || view.phase == sim::PHASE::OVER) return;
		DrawCentered("Game ended", 120.0f, 30, tag_color);
		DrawCentered(message.c_str(), 160.0f, 10, text_color);
		raylib::DrawText("Esc: menu", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
	};

};

// Turns a click on the hand into a command. Only the sim decides whether it is legal; this
// just avoids sending ones that obviously aren't.
std::optional<sim::Command> Pages::HandClick(const GameComponents &components, const sim::PlayerView &view, uint8_t player, raylib::Vector2 mouse, bool left, bool right)
{
	const bool announcing = view.announced == sim::NO_CARD;

	for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot)
	{
		if (!components.hand[slot].contains(mouse)) continue;

		const bool in_hand = slot >= view.selected;
		const bool can_announce = announcing && slot < view.drawn;
		const bool can_select = !announcing && in_hand && view.selected < sim::PLAY_SIZE;
		const bool can_swap = !announcing && in_hand && !view.swapped && view.hand[slot] != view.announced;

		if (left && can_announce) return sim::Command{player, sim::CommandType::AnnounceCard, slot};
		if (left && can_select) return sim::Command{player, sim::CommandType::SelectCard, slot};
		if (right && can_swap) return sim::Command{player, sim::CommandType::SwapCard, slot};
	}

	return std::nullopt;
};

void Pages::DealGameScreen(GameComponents &components)
{
	const raylib::Vector2 deck_position = DeckPosition();

	for (std::size_t i = 0; i < components.deck_cards.size(); ++i)
	{
		const float offset = i * 2.0f;
		components.deck_cards[i].place({deck_position.x - offset, deck_position.y - offset}, 0.0f, false);
	};

	components.hand_ids.fill(sim::NO_CARD);
	components.laid_out_selected = 0;
	components.shown_round = 0;
	components.opponent_announced_id = sim::NO_CARD;
	components.my_played_visible = false;
	components.my_played_timer = 0.0f;
	components.last_seen_selected = 0;
	components.announce_clicked = false;
	components.pulsed_announced = sim::NO_CARD;
	components.announce_pulse = 0.0f;
	components.notice.clear();
	components.notice_timer = 0.0f;

	for (std::size_t i = 0; i < components.opponent_cards.size(); ++i)
	{
		Render::Card &card = components.opponent_cards[i];
		card.place(deck_position, 0.0f, false);
		card.move_to(RowPosition(opponent_row_y, i, components.opponent_cards.size()), RestRotation(), deal_interval * i);
	};
};

void Pages::RelayoutGameScreen(GameComponents &components)
{
	const raylib::Vector2 deck_position = DeckPosition();

	for (std::size_t i = 0; i < components.deck_cards.size(); ++i)
	{
		const float offset = i * 2.0f;
		components.deck_cards[i].place({deck_position.x - offset, deck_position.y - offset}, 0.0f, false);
	};

	// Force SyncHand to move every hand card to its slot for the new size on the next frame.
	components.laid_out_selected = sim::NO_CARD;

	for (std::size_t i = 0; i < components.opponent_cards.size(); ++i)
		components.opponent_cards[i].move_to(RowPosition(opponent_row_y, i, components.opponent_cards.size()), RestRotation(), 0.0f);

	components.opponent_announced.move_to({deck_position.x - 110.0f, opponent_row_y}, 0.0f, 0.0f);

	for (std::size_t i = 0; i < components.my_played.size(); ++i)
	{
		const raylib::Vector2 target = components.my_played_timer > 0.0f ? RowPosition(PlayRowY(), i, sim::PLAY_SIZE) : deck_position;
		components.my_played[i].move_to(target, 0.0f, 0.0f);
	}
};

void Pages::DrawGameScreen(GameComponents &components, GameSession &session)
{
	const GameSession::Status status = session.status();
	const std::optional<sim::PlayerView> latest = session.view();
	if (!latest)
	{
		DrawWaitingScreen(status, session.message());
		return;
	}

	const sim::PlayerView &view = *latest;
	const uint8_t self = session.player();
	const sim::CardTable &cards = session.cards();
	const float delta_time = raylib::GetFrameTime();

	SyncReveal(components, view, cards, self);
	SyncHand(components, view, cards);
	UpdateReveal(components, view, delta_time);

	// During the announce window, dim the cards that can't be announced (only new ones can).
	const bool announcing = view.phase == sim::PHASE::ROUND && view.announced == sim::NO_CARD;
	for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot) components.hand[slot].dim_to(announcing && slot >= view.drawn);

	if (components.notice_timer > 0.0f) components.notice_timer -= delta_time;
	if (components.announce_pulse > 0.0f) components.announce_pulse -= delta_time;

	for (Render::Card &card : components.deck_cards) card.update(delta_time);
	for (Render::Card &card : components.my_played) card.update(delta_time);
	for (Render::Card &card : components.opponent_cards) card.update(delta_time);
	components.opponent_announced.update(delta_time);
	for (Render::Card &card : components.hand) card.update(delta_time);

	Render::DrawTable();
	for (const Render::Card &card : components.deck_cards) card.draw();

	if (view.phase == sim::PHASE::CLASS)
	{
		DrawClassPicker(view, session);
		raylib::DrawText("Esc: menu", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
		DrawConnectionLost(status, view, session.message());
		return;
	}

	for (const Render::Card &card : components.opponent_cards) card.draw();
	if (components.opponent_announced_id != sim::NO_CARD) components.opponent_announced.draw();
	DrawStatus(view, self);

	// Once the connection is gone, clicks can't do anything, so don't offer them.
	if (view.phase == sim::PHASE::ROUND && status != GameSession::Status::ENDED) DrawRound(components, view, session);
	if (view.phase == sim::PHASE::BREAK) DrawBreak(view);

	if (components.announce_pulse > 0.0f)
	{
		for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot)
			if (view.hand[slot] == view.announced) components.hand[slot].lift_to(true);
	}

	if (components.my_played_visible)
		for (const Render::Card &card : components.my_played) card.draw();
	for (const Render::Card &card : components.hand) card.draw();

	if (components.notice_timer > 0.0f) DrawCentered(components.notice.c_str(), 163.0f, 10, tag_color);

	if (view.phase == sim::PHASE::ROUND)
	{
		for (uint8_t slot = 0; slot < sim::HAND_SIZE; ++slot)
		{
			if (view.hand[slot] == view.announced) DrawTag(components.hand[slot], "ANNOUNCED");
			else if (view.announced == sim::NO_CARD && slot < view.drawn) DrawTag(components.hand[slot], "NEW");
		}
	}

	if (view.phase == sim::PHASE::OVER)
	{
		DrawCentered(view.winner == self ? "You win!" : "You lose", 120.0f, 30, tag_color);
		raylib::DrawText("Esc: menu", 24, raylib::GetScreenHeight() - 32, 10, hint_color);
	}

	DrawConnectionLost(status, view, session.message());
}
