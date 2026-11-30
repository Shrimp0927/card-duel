#include "rules.hpp"
#include <algorithm>

namespace
{
	using DamageTable = std::array<std::array<uint8_t, sim::PLAY_SIZE>, sim::MAX_PLAYERS>;

	void Counter(sim::EFFECT effect, const sim::CardTable &cards, const sim::PlayedCards &played, DamageTable &damage)
	{
		for (uint8_t player = 0; player < sim::MAX_PLAYERS; ++player)
		{
			const uint8_t opponent = sim::MAX_PLAYERS - 1 - player;

			for (uint8_t slot = 0; slot < sim::PLAY_SIZE; ++slot)
			{
				const sim::Card &card = cards[played[player][slot]];
				if (card.effect != effect) continue;

				uint8_t target = sim::PLAY_SIZE;
				for (uint8_t other = 0; other < sim::PLAY_SIZE; ++other)
				{
					const sim::Card &attack = cards[played[opponent][other]];
					if (attack.effect != sim::EFFECT::ATTACK || attack.color != card.color) continue;
					if (damage[opponent][other] == 0) continue;
					if (target == sim::PLAY_SIZE || damage[opponent][other] > damage[opponent][target]) target = other;
				}

				if (target == sim::PLAY_SIZE) continue;
				if (effect == sim::EFFECT::DISABLE) damage[opponent][target] = 0;
				if (effect == sim::EFFECT::DEFEND) damage[opponent][target] -= std::min(damage[opponent][target], card.value);
			}
		}
	};
};

sim::RoundResult sim::ResolveRound(const CardTable &cards, const PlayedCards &played, const Classes &classes, const Health &hp, uint16_t round)
{
	const uint8_t late_bonus = round >= LATE_ROUND ? LATE_BONUS : 0;
	DamageTable damage = {};
	RoundResult result;

	result.played = played;
	result.hp = hp;

	for (uint8_t player = 0; player < MAX_PLAYERS; ++player)
	{
		for (uint8_t slot = 0; slot < PLAY_SIZE; ++slot)
		{
			const Card &card = cards[played[player][slot]];
			const uint8_t class_bonus = card.color == classes[player] ? CLASS_BONUS : 0;

			if (card.effect == EFFECT::ATTACK) damage[player][slot] = card.value + class_bonus + late_bonus;
			if (card.effect == EFFECT::PURE_ATTACK) damage[player][slot] = card.value + late_bonus;
		}
	}

	Counter(EFFECT::DISABLE, cards, played, damage);
	Counter(EFFECT::DEFEND, cards, played, damage);

	for (uint8_t player = 0; player < MAX_PLAYERS; ++player)
	{
		const uint8_t opponent = MAX_PLAYERS - 1 - player;

		for (uint8_t slot = 0; slot < PLAY_SIZE; ++slot)
		{
			result.damage[player] += damage[opponent][slot];
		}

		result.hp[player] -= result.damage[player];
	}

	for (uint8_t player = 0; player < MAX_PLAYERS; ++player)
	{
		for (uint8_t slot = 0; slot < PLAY_SIZE; ++slot)
		{
			const Card &card = cards[played[player][slot]];
			if (card.effect != EFFECT::HEAL || result.hp[player] <= 0) continue;

			const int8_t healed_hp = static_cast<int8_t>(std::min<int>(result.hp[player] + card.value, MAX_HP));
			result.healed[player] += healed_hp - result.hp[player];
			result.hp[player] = healed_hp;
		}
	}

	return result;
};

sim::OUTCOME sim::CheckRound(const Health &hp)
{
	if (hp[0] > 0 && hp[1] > 0) return OUTCOME::CONTINUE;
	if (hp[0] == hp[1]) return OUTCOME::SUDDEN_DEATH;

	return hp[0] > hp[1] ? OUTCOME::FIRST_WINS : OUTCOME::SECOND_WINS;
};
