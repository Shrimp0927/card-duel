#pragma once
#include <array>
#include <cstdint>
#include <random>
#include "command.hpp"
#include "rules.hpp"

namespace sim
{
	enum class PHASE : uint8_t
	{
		CLASS = 0,
		ROUND = 1,
		OVER = 2,
		// Between rounds, for BREAK_STEPS: the last round's result is in, the next round is dealt
		// and numbered, but its clock hasn't started and no moves are accepted.
		BREAK = 3,
	};

	struct Player
	{
		std::array<uint8_t, MAX_CARDS> cards = {};
		COLOR color = COLOR::RED;
		int8_t hp = MAX_HP;
		uint8_t selected = 0;
		uint8_t drawn = 0;
		uint8_t announced = NO_CARD;
		bool swapped = false;
		bool has_class = false;
	};

	struct PlayerView
	{
		PHASE phase;
		uint16_t round;
		uint8_t steps_left; // ROUND: until the round resolves. BREAK: until the round starts.
		uint8_t winner;
		std::array<uint8_t, HAND_SIZE> hand;
		uint8_t selected;
		uint8_t drawn;
		uint8_t announced;
		bool swapped;
		bool has_class;
		COLOR color;
		int8_t hp;
		bool opponent_has_class;
		COLOR opponent_color;
		int8_t opponent_hp;
		uint8_t opponent_announced;
		RoundResult last_result;
	};

	class SimState
	{
	private:
		CardTable card_table;
		std::mt19937 rng;
		std::array<Player, MAX_PLAYERS> players;
		RoundResult last_result;
		PHASE phase = PHASE::CLASS;
		uint16_t round = 1;
		uint8_t step = 0;
		uint8_t winner = NO_PLAYER;

		uint8_t random_index(uint8_t low, uint8_t high);
		bool can_move(uint8_t player) const;
		void tick();
		void deal();
		void fill_announce(Player &player);
		void fill_moves(Player &player);
		void resolve();
		void check();
		void refill(Player &player);
		void end_round();

	public:
		explicit SimState(const CardTable &card_table);
		SimState(const CardTable &card_table, uint32_t seed);
		~SimState() = default;
		bool pick_class(uint8_t player, COLOR color);
		bool announce_card(uint8_t player, uint8_t hand_index);
		bool swap_card(uint8_t player, uint8_t hand_index);
		bool select_card(uint8_t player, uint8_t hand_index);
		bool clear_selection(uint8_t player);
		// Dispatch a queued command to the matching action. False if it was rejected.
		bool apply(const Command &command);
		PlayerView get_view(uint8_t player) const;
		const Player &get_player(uint8_t player) const;
		void update();
	};
};
