#pragma once
#include <array>
#include <cstdint>

namespace sim
{
	constexpr uint8_t MAX_CARDS = 52;
	constexpr uint8_t MAX_PLAYERS = 2;
	constexpr uint8_t HAND_SIZE = 7;
	constexpr uint8_t PLAY_SIZE = 2;
	constexpr uint8_t NO_CARD = 255;
	constexpr uint8_t NO_PLAYER = 255;
	constexpr int8_t MAX_HP = 30;
	constexpr int8_t SUDDEN_DEATH_HP = 1;
	constexpr uint8_t CLASS_BONUS = 1;
	constexpr uint8_t LATE_ROUND = 7;
	constexpr uint8_t LATE_BONUS = 2;
	constexpr uint8_t STEPS_PER_ROUND = 240;
	constexpr uint8_t ANNOUNCE_STEPS = 60;
	// The pause after each round resolves (2 s) before the next round's clock starts.
	constexpr uint8_t BREAK_STEPS = 60;

	enum class COLOR : uint8_t
	{
		RED = 0,
		BLACK = 1,
	};

	enum class EFFECT : uint8_t
	{
		ATTACK = 0,
		PURE_ATTACK = 1,
		DEFEND = 2,
		DISABLE = 3,
		HEAL = 4,
	};

	enum class OUTCOME : uint8_t
	{
		CONTINUE = 0,
		FIRST_WINS = 1,
		SECOND_WINS = 2,
		SUDDEN_DEATH = 3,
	};

	struct Card
	{
		COLOR color;
		EFFECT effect;
		uint8_t value;
	};

	using CardTable = std::array<Card, MAX_CARDS>;

	constexpr CardTable MakeCards()
	{
		CardTable cards = {};

		for (uint8_t id = 0; id < MAX_CARDS; ++id)
		{
			const uint8_t suit = id / 13;
			const uint8_t rank = id % 13;
			const COLOR color = suit < 2 ? COLOR::RED : COLOR::BLACK;

			if (rank < 4) cards[id] = {color, EFFECT::ATTACK, 3};
			else if (rank < 6) cards[id] = {color, EFFECT::PURE_ATTACK, 2};
			else if (rank < 9) cards[id] = {color, EFFECT::DEFEND, 2};
			else if (rank < 11) cards[id] = {color, EFFECT::DISABLE, 0};
			else cards[id] = {color, EFFECT::HEAL, 3};
		}

		return cards;
	};

	inline constexpr CardTable CARDS = MakeCards();

	using PlayedCards = std::array<std::array<uint8_t, PLAY_SIZE>, MAX_PLAYERS>;
	using Classes = std::array<COLOR, MAX_PLAYERS>;
	using Health = std::array<int8_t, MAX_PLAYERS>;

	struct RoundResult
	{
		PlayedCards played = {{{NO_CARD, NO_CARD}, {NO_CARD, NO_CARD}}};
		std::array<uint8_t, MAX_PLAYERS> damage = {};
		std::array<uint8_t, MAX_PLAYERS> healed = {};
		Health hp = {MAX_HP, MAX_HP};
	};

	RoundResult ResolveRound(const CardTable &cards, const PlayedCards &played, const Classes &classes, const Health &hp, uint16_t round);
	OUTCOME CheckRound(const Health &hp);
};
