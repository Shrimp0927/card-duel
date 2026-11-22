#pragma once
#include <array>
#include <cstdint>
#include <string>
#include "command.hpp"

namespace sim
{
	static constexpr uint8_t MAX_CARDS = 52;
	static constexpr uint8_t MAX_PLAYERS = 2;

	enum class TYPE : uint8_t
	{
		PURE = 1,
		PHYSICAL = 2,
		SPELL = 3,
	};
	
	struct Card
	{
		TYPE type;
		uint8_t value;
	};
	
	struct Player
	{
		TYPE type;
		uint8_t id;
		uint8_t hp;
	};
	
	
	class SimState
	{
	private:
		uint16_t round = 1;
		uint8_t step = 0;
		uint8_t steps_per_round = 180; // 6 seconds
		std::array<Card, MAX_CARDS> cards;
		std::array<std::string, MAX_CARDS> card_descriptions;
		std::array<Player, MAX_PLAYERS> players;
		void tick(); // increments step. ~30 = 1s in real time.
	
	public:
		SimState();
		~SimState();
		std::pair<uint8_t, uint8_t> get_player_cards(uint8_t player);
		std::pair<uint8_t, uint8_t> play_cards(uint8_t player);
		void update();
		void apply(const Command& c);
	};
};
