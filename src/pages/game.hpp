#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
// Before raylib: raylib.h is wrapped in a namespace, so std headers pulled in after it break,
// and its color macros (RED, BLACK) would clobber sim::COLOR.
#include "../session/game_session.hpp"
#include "common.hpp"
#include "../render/card.hpp"
#include "../render/table.hpp"

namespace Pages
{
	// The seat you play in single player. The sim's timer plays for the other seat. In
	// multiplayer the server assigns the seat (GameSession::player()).
	constexpr uint8_t LOCAL_PLAYER = 0;

	struct GameComponents
	{
		std::array<Render::Card, 3> deck_cards;

		// Hand slot i shows view.hand[i]. Ids are tracked so a card that changes slot (select
		// moves it into the play row) slides there instead of being re-dealt.
		std::array<Render::Card, sim::HAND_SIZE> hand;
		std::array<uint8_t, sim::HAND_SIZE> hand_ids;
		uint8_t laid_out_selected;

		// The opponent's cards from the last resolved round, face down before the first one.
		std::array<Render::Card, sim::PLAY_SIZE> opponent_cards;
		uint16_t shown_round;

		Render::Card opponent_announced;
		uint8_t opponent_announced_id;

		// Your cards from the last resolved round, including any the timer picked for you. They
		// sit in the play row for the reveal, then go back to the deck.
		std::array<Render::Card, sim::PLAY_SIZE> my_played;
		bool my_played_visible;
		float my_played_timer;
		// How many cards you had picked as of the last frame, to tell how many the timer added.
		uint8_t last_seen_selected;

		// Pop the announced card when it appears; note when the timer announced for you.
		bool announce_clicked;
		uint8_t pulsed_announced;
		float announce_pulse;

		std::string notice;
		float notice_timer;
	};

	void DealGameScreen(GameComponents &components);
	// The command a click at `mouse` on the hand would send for `player`, if any.
	std::optional<sim::Command> HandClick(const GameComponents &components, const sim::PlayerView &view, uint8_t player, raylib::Vector2 mouse, bool left, bool right);
	// Moves every card to its place for the current window size. Call after a resize.
	void RelayoutGameScreen(GameComponents &components);
	// Works the same for single player and multiplayer; only the session differs.
	void DrawGameScreen(GameComponents &components, GameSession &session);
};
