#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "sim/rules.hpp"

namespace
{
	using Pair = std::array<uint8_t, sim::PLAY_SIZE>;

	const Pair HEALS = {11, 12};
	const Pair DEFENDS = {6, 7};
	const std::array<sim::COLOR, 2> COLORS = {sim::COLOR::RED, sim::COLOR::BLACK};

	sim::COLOR Other(sim::COLOR color)
	{
		return color == sim::COLOR::RED ? sim::COLOR::BLACK : sim::COLOR::RED;
	};

	uint8_t OtherHeal(uint8_t heal)
	{
		return heal == HEALS[0] ? HEALS[1] : HEALS[0];
	};

	std::vector<uint8_t> CardsWith(sim::EFFECT effect)
	{
		std::vector<uint8_t> cards;

		for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
		{
			if (sim::CARDS[id].effect == effect) cards.push_back(id);
		}

		return cards;
	};

	std::vector<uint8_t> CardsWith(sim::EFFECT effect, sim::COLOR color)
	{
		std::vector<uint8_t> cards;

		for (uint8_t id : CardsWith(effect))
		{
			if (sim::CARDS[id].color == color) cards.push_back(id);
		}

		return cards;
	};

	sim::RoundResult Play(Pair first, Pair second, sim::Classes classes, sim::Health hp = {sim::MAX_HP, sim::MAX_HP}, uint16_t round = 1)
	{
		return sim::ResolveRound(sim::CARDS, {first, second}, classes, hp, round);
	};

	uint8_t DamageDealt(Pair attacker_cards, sim::COLOR attacker_class, Pair defender_cards, uint16_t round = 1)
	{
		const sim::RoundResult as_first = Play(attacker_cards, defender_cards, {attacker_class, sim::COLOR::RED}, {sim::MAX_HP, sim::MAX_HP}, round);
		const sim::RoundResult as_second = Play(defender_cards, attacker_cards, {sim::COLOR::RED, attacker_class}, {sim::MAX_HP, sim::MAX_HP}, round);

		REQUIRE(as_first.damage[1] == as_second.damage[0]);
		return as_first.damage[1];
	};
};

TEST_CASE("Hearts and diamonds are red, spades and clubs are black")
{
	for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
	{
		CAPTURE(static_cast<int>(id));
		const uint8_t suit = id / 13;
		CHECK(sim::CARDS[id].color == (suit < 2 ? sim::COLOR::RED : sim::COLOR::BLACK));
	}
};

TEST_CASE("Each rank has the effect and value from the rules table")
{
	const std::array<sim::EFFECT, 13> effects = {
		sim::EFFECT::ATTACK, sim::EFFECT::ATTACK, sim::EFFECT::ATTACK, sim::EFFECT::ATTACK,
		sim::EFFECT::PURE_ATTACK, sim::EFFECT::PURE_ATTACK,
		sim::EFFECT::DEFEND, sim::EFFECT::DEFEND, sim::EFFECT::DEFEND,
		sim::EFFECT::DISABLE, sim::EFFECT::DISABLE,
		sim::EFFECT::HEAL, sim::EFFECT::HEAL,
	};
	const std::array<uint8_t, 13> values = {3, 3, 3, 3, 2, 2, 2, 2, 2, 0, 0, 3, 3};

	for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
	{
		CAPTURE(static_cast<int>(id));
		CHECK(sim::CARDS[id].effect == effects[id % 13]);
		CHECK(sim::CARDS[id].value == values[id % 13]);
	}
};

TEST_CASE("Each deck has the card counts listed in the rules")
{
	CHECK(CardsWith(sim::EFFECT::ATTACK, sim::COLOR::RED).size() == 8);
	CHECK(CardsWith(sim::EFFECT::ATTACK, sim::COLOR::BLACK).size() == 8);
	CHECK(CardsWith(sim::EFFECT::PURE_ATTACK).size() == 8);
	CHECK(CardsWith(sim::EFFECT::DEFEND, sim::COLOR::RED).size() == 6);
	CHECK(CardsWith(sim::EFFECT::DEFEND, sim::COLOR::BLACK).size() == 6);
	CHECK(CardsWith(sim::EFFECT::DISABLE, sim::COLOR::RED).size() == 4);
	CHECK(CardsWith(sim::EFFECT::DISABLE, sim::COLOR::BLACK).size() == 4);
	CHECK(CardsWith(sim::EFFECT::HEAL).size() == 8);
};

TEST_CASE("An attack deals 3 damage")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		CAPTURE(static_cast<int>(attack));
		const sim::COLOR other_class = Other(sim::CARDS[attack].color);
		CHECK(DamageDealt({attack, HEALS[0]}, other_class, HEALS) == 3);
		CHECK(DamageDealt({HEALS[0], attack}, other_class, HEALS) == 3);
	}
};

TEST_CASE("Two attacks add their damage together")
{
	for (sim::COLOR first_color : COLORS)
	{
		for (sim::COLOR second_color : COLORS)
		{
			const uint8_t first = CardsWith(sim::EFFECT::ATTACK, first_color)[0];
			const uint8_t second = CardsWith(sim::EFFECT::ATTACK, second_color)[1];
			const uint8_t bonus = (first_color == sim::COLOR::RED ? 1 : 0) + (second_color == sim::COLOR::RED ? 1 : 0);
			CHECK(DamageDealt({first, second}, sim::COLOR::RED, HEALS) == 6 + bonus);
		}
	}
};

TEST_CASE("Attacks of your class color deal +1 damage")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		CAPTURE(static_cast<int>(attack));
		const sim::COLOR color = sim::CARDS[attack].color;
		CHECK(DamageDealt({attack, HEALS[0]}, color, HEALS) == 4);
		CHECK(DamageDealt({attack, HEALS[0]}, Other(color), HEALS) == 3);
	}
};

TEST_CASE("The class bonus comes from the attacker's class, not the defender's")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		CAPTURE(static_cast<int>(attack));
		const sim::COLOR color = sim::CARDS[attack].color;
		CHECK(Play({attack, HEALS[0]}, HEALS, {Other(color), color}).damage[1] == 3);
		CHECK(Play({attack, HEALS[0]}, HEALS, {color, Other(color)}).damage[1] == 4);
	}
};

TEST_CASE("A pure attack deals 2 damage and never gets the class bonus")
{
	for (uint8_t pure : CardsWith(sim::EFFECT::PURE_ATTACK))
	{
		for (sim::COLOR attacker_class : COLORS)
		{
			CAPTURE(static_cast<int>(pure));
			CHECK(DamageDealt({pure, HEALS[0]}, attacker_class, HEALS) == 2);
		}
	}
};

TEST_CASE("A pure attack can't be defended")
{
	for (uint8_t pure : CardsWith(sim::EFFECT::PURE_ATTACK))
	{
		for (uint8_t defend : CardsWith(sim::EFFECT::DEFEND))
		{
			CAPTURE(static_cast<int>(pure), static_cast<int>(defend));
			CHECK(DamageDealt({pure, HEALS[0]}, sim::COLOR::RED, {defend, HEALS[0]}) == 2);
		}
	}
};

TEST_CASE("A pure attack can't be disabled")
{
	for (uint8_t pure : CardsWith(sim::EFFECT::PURE_ATTACK))
	{
		for (uint8_t disable : CardsWith(sim::EFFECT::DISABLE))
		{
			CAPTURE(static_cast<int>(pure), static_cast<int>(disable));
			CHECK(DamageDealt({pure, HEALS[0]}, sim::COLOR::RED, {disable, HEALS[0]}) == 2);
		}
	}
};

TEST_CASE("A defend reduces one enemy attack of the same color by 2")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t defend : CardsWith(sim::EFFECT::DEFEND, color))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(defend));
			CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {defend, HEALS[0]}) == 1);
			CHECK(DamageDealt({attack, HEALS[0]}, color, {defend, HEALS[0]}) == 2);
		}
	}
};

TEST_CASE("A defend does nothing to an attack of the other color")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t defend : CardsWith(sim::EFFECT::DEFEND, Other(color)))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(defend));
			CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {defend, HEALS[0]}) == 3);
		}
	}
};

TEST_CASE("Defends never reduce an attack below 0 damage")
{
	for (sim::COLOR color : COLORS)
	{
		const std::vector<uint8_t> defends = CardsWith(sim::EFFECT::DEFEND, color);

		for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK, color))
		{
			CAPTURE(static_cast<int>(attack));
			const sim::RoundResult result = Play({attack, HEALS[0]}, {defends[0], defends[1]}, {Other(color), sim::COLOR::RED});
			CHECK(result.damage[1] == 0);
			CHECK(result.hp[1] == sim::MAX_HP);
		}
	}
};

TEST_CASE("Each defend reduces the remaining attack that would deal the most damage")
{
	for (sim::COLOR color : COLORS)
	{
		const std::vector<uint8_t> attacks = CardsWith(sim::EFFECT::ATTACK, color);
		const std::vector<uint8_t> defends = CardsWith(sim::EFFECT::DEFEND, color);

		CHECK(DamageDealt({attacks[0], attacks[1]}, Other(color), {defends[0], HEALS[0]}) == 4);
		CHECK(DamageDealt({attacks[0], attacks[1]}, Other(color), {defends[0], defends[1]}) == 2);
		CHECK(DamageDealt({attacks[0], attacks[1]}, color, {defends[0], defends[1]}) == 4);
	}
};

TEST_CASE("A defend only reduces the attack of its own color when both colors attack")
{
	for (sim::COLOR color : COLORS)
	{
		const uint8_t same = CardsWith(sim::EFFECT::ATTACK, color)[0];
		const uint8_t other = CardsWith(sim::EFFECT::ATTACK, Other(color))[0];

		for (uint8_t defend : CardsWith(sim::EFFECT::DEFEND, color))
		{
			CAPTURE(static_cast<int>(defend));
			CHECK(DamageDealt({same, other}, color, {defend, HEALS[0]}) == 2 + 3);
			CHECK(DamageDealt({other, same}, Other(color), {defend, HEALS[0]}) == 4 + 1);
		}
	}
};

TEST_CASE("Your defends never affect your own attacks")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t defend : CardsWith(sim::EFFECT::DEFEND, color))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(defend));
			CHECK(DamageDealt({attack, defend}, Other(color), HEALS) == 3);
		}
	}
};

TEST_CASE("A disable cancels one enemy attack of the same color")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t disable : CardsWith(sim::EFFECT::DISABLE, color))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(disable));
			CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {disable, HEALS[0]}) == 0);
			CHECK(DamageDealt({attack, HEALS[0]}, color, {disable, HEALS[0]}) == 0);
		}
	}
};

TEST_CASE("A disable does nothing to an attack of the other color")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t disable : CardsWith(sim::EFFECT::DISABLE, Other(color)))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(disable));
			CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {disable, HEALS[0]}) == 3);
		}
	}
};

TEST_CASE("Each disable cancels only one attack")
{
	for (sim::COLOR color : COLORS)
	{
		const std::vector<uint8_t> attacks = CardsWith(sim::EFFECT::ATTACK, color);
		const std::vector<uint8_t> disables = CardsWith(sim::EFFECT::DISABLE, color);

		CHECK(DamageDealt({attacks[0], attacks[1]}, Other(color), {disables[0], HEALS[0]}) == 3);
		CHECK(DamageDealt({attacks[0], attacks[1]}, color, {disables[0], HEALS[0]}) == 4);
		CHECK(DamageDealt({attacks[0], attacks[1]}, color, {disables[0], disables[1]}) == 0);
	}
};

TEST_CASE("A disable only cancels the attack of its own color when both colors attack")
{
	for (sim::COLOR color : COLORS)
	{
		const uint8_t same = CardsWith(sim::EFFECT::ATTACK, color)[0];
		const uint8_t other = CardsWith(sim::EFFECT::ATTACK, Other(color))[0];

		for (uint8_t disable : CardsWith(sim::EFFECT::DISABLE, color))
		{
			CAPTURE(static_cast<int>(disable));
			CHECK(DamageDealt({same, other}, color, {disable, HEALS[0]}) == 3);
			CHECK(DamageDealt({other, same}, Other(color), {disable, HEALS[0]}) == 4);
		}
	}
};

TEST_CASE("Your disables never affect your own attacks")
{
	for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
	{
		const sim::COLOR color = sim::CARDS[attack].color;

		for (uint8_t disable : CardsWith(sim::EFFECT::DISABLE, color))
		{
			CAPTURE(static_cast<int>(attack), static_cast<int>(disable));
			CHECK(DamageDealt({attack, disable}, Other(color), HEALS) == 3);
		}
	}
};

TEST_CASE("A disable and a defend of the same color cancel one attack and reduce the other")
{
	for (sim::COLOR color : COLORS)
	{
		const std::vector<uint8_t> attacks = CardsWith(sim::EFFECT::ATTACK, color);
		const uint8_t disable = CardsWith(sim::EFFECT::DISABLE, color)[0];
		const uint8_t defend = CardsWith(sim::EFFECT::DEFEND, color)[0];

		CHECK(DamageDealt({attacks[0], attacks[1]}, Other(color), {disable, defend}) == 1);
		CHECK(DamageDealt({attacks[0], attacks[1]}, Other(color), {defend, disable}) == 1);
		CHECK(DamageDealt({attacks[0], attacks[1]}, color, {disable, defend}) == 2);
	}
};

TEST_CASE("Both players lose HP at the same time")
{
	const uint8_t red_attack = CardsWith(sim::EFFECT::ATTACK, sim::COLOR::RED)[0];
	const uint8_t black_attack = CardsWith(sim::EFFECT::ATTACK, sim::COLOR::BLACK)[0];
	const uint8_t other_black_attack = CardsWith(sim::EFFECT::ATTACK, sim::COLOR::BLACK)[1];
	const uint8_t pure = CardsWith(sim::EFFECT::PURE_ATTACK)[0];

	const sim::RoundResult trade = Play({red_attack, pure}, {black_attack, other_black_attack}, {sim::COLOR::RED, sim::COLOR::RED});
	CHECK(trade.damage[0] == 6);
	CHECK(trade.damage[1] == 6);
	CHECK(trade.hp[0] == 24);
	CHECK(trade.hp[1] == 24);

	const sim::RoundResult lethal = Play({red_attack, pure}, {black_attack, pure}, {sim::COLOR::RED, sim::COLOR::RED}, {4, 5});
	CHECK(lethal.hp[0] == -1);
	CHECK(lethal.hp[1] == -1);
};

TEST_CASE("A heal restores 3 HP")
{
	for (uint8_t heal : CardsWith(sim::EFFECT::HEAL))
	{
		CAPTURE(static_cast<int>(heal));
		const sim::RoundResult as_first = Play({heal, DEFENDS[0]}, DEFENDS, {sim::COLOR::RED, sim::COLOR::BLACK}, {20, 20});
		const sim::RoundResult as_second = Play(DEFENDS, {DEFENDS[0], heal}, {sim::COLOR::RED, sim::COLOR::BLACK}, {20, 20});

		CHECK(as_first.hp[0] == 23);
		CHECK(as_first.healed[0] == 3);
		CHECK(as_first.hp[1] == 20);
		CHECK(as_first.healed[1] == 0);
		CHECK(as_second.hp[1] == 23);
		CHECK(as_second.healed[1] == 3);
		CHECK(as_second.hp[0] == 20);
	}
};

TEST_CASE("Two heals restore 6 HP")
{
	const std::vector<uint8_t> heals = CardsWith(sim::EFFECT::HEAL);
	const sim::RoundResult result = Play({heals[0], heals[7]}, HEALS, {sim::COLOR::RED, sim::COLOR::BLACK}, {10, 30});

	CHECK(result.hp[0] == 16);
	CHECK(result.healed[0] == 6);
};

TEST_CASE("Heals never raise HP above 30")
{
	for (uint8_t heal : CardsWith(sim::EFFECT::HEAL))
	{
		for (int8_t hp = 25; hp <= 30; ++hp)
		{
			CAPTURE(static_cast<int>(heal), static_cast<int>(hp));
			const sim::RoundResult one = Play({heal, DEFENDS[0]}, DEFENDS, {sim::COLOR::RED, sim::COLOR::BLACK}, {hp, 30});
			const sim::RoundResult two = Play({heal, OtherHeal(heal)}, DEFENDS, {sim::COLOR::RED, sim::COLOR::BLACK}, {hp, 30});

			CHECK(one.hp[0] == std::min<int>(hp + 3, 30));
			CHECK(one.healed[0] == std::min<int>(3, 30 - hp));
			CHECK(two.hp[0] == std::min<int>(hp + 6, 30));
			CHECK(two.healed[0] == std::min<int>(6, 30 - hp));
		}
	}
};

TEST_CASE("Heals resolve after attacks")
{
	const uint8_t attack = CardsWith(sim::EFFECT::ATTACK, sim::COLOR::RED)[0];

	for (uint8_t heal : CardsWith(sim::EFFECT::HEAL))
	{
		CAPTURE(static_cast<int>(heal));
		const sim::RoundResult result = Play({attack, HEALS[0]}, {heal, CardsWith(sim::EFFECT::DEFEND, sim::COLOR::BLACK)[0]}, {sim::COLOR::BLACK, sim::COLOR::BLACK});

		CHECK(result.damage[1] == 3);
		CHECK(result.healed[1] == 3);
		CHECK(result.hp[1] == 30);
	}
};

TEST_CASE("A player at 0 HP or below can't heal")
{
	const uint8_t attack = CardsWith(sim::EFFECT::ATTACK, sim::COLOR::RED)[0];
	const uint8_t black_defend = CardsWith(sim::EFFECT::DEFEND, sim::COLOR::BLACK)[0];

	for (uint8_t heal : CardsWith(sim::EFFECT::HEAL))
	{
		for (int8_t hp = 1; hp <= 4; ++hp)
		{
			CAPTURE(static_cast<int>(heal), static_cast<int>(hp));
			const sim::RoundResult result = Play({attack, black_defend}, {heal, OtherHeal(heal)}, {sim::COLOR::BLACK, sim::COLOR::BLACK}, {30, hp});

			if (hp <= 3)
			{
				CHECK(result.hp[1] == hp - 3);
				CHECK(result.healed[1] == 0);
			}
			else
			{
				CHECK(result.hp[1] == 1 + 6);
				CHECK(result.healed[1] == 6);
			};
		}
	}
};

TEST_CASE("From round 7 on every attack deals +2 damage, including pure attacks")
{
	for (uint16_t round = 1; round <= 12; ++round)
	{
		const uint8_t bonus = round >= 7 ? 2 : 0;

		for (uint8_t attack : CardsWith(sim::EFFECT::ATTACK))
		{
			CAPTURE(round, static_cast<int>(attack));
			const sim::COLOR color = sim::CARDS[attack].color;
			CHECK(DamageDealt({attack, HEALS[0]}, Other(color), HEALS, round) == 3 + bonus);
			CHECK(DamageDealt({attack, HEALS[0]}, color, HEALS, round) == 4 + bonus);
		}

		for (uint8_t pure : CardsWith(sim::EFFECT::PURE_ATTACK))
		{
			CAPTURE(round, static_cast<int>(pure));
			CHECK(DamageDealt({pure, HEALS[0]}, sim::COLOR::RED, HEALS, round) == 2 + bonus);
		}
	}
};

TEST_CASE("The late game bonus applies before defends and disables")
{
	for (sim::COLOR color : COLORS)
	{
		const uint8_t attack = CardsWith(sim::EFFECT::ATTACK, color)[0];
		const uint8_t defend = CardsWith(sim::EFFECT::DEFEND, color)[0];
		const uint8_t other_defend = CardsWith(sim::EFFECT::DEFEND, color)[1];
		const uint8_t disable = CardsWith(sim::EFFECT::DISABLE, color)[0];

		CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {defend, HEALS[0]}, 7) == 3);
		CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {defend, other_defend}, 7) == 1);
		CHECK(DamageDealt({attack, HEALS[0]}, Other(color), {disable, HEALS[0]}, 7) == 0);
	}
};

TEST_CASE("The game continues while both players are above 0 HP")
{
	for (int8_t first = 1; first <= 30; ++first)
	{
		for (int8_t second = 1; second <= 30; ++second)
		{
			CHECK(sim::CheckRound({first, second}) == sim::OUTCOME::CONTINUE);
		}
	}
};

TEST_CASE("If one player is at 0 HP or below, the other player wins")
{
	for (int8_t loser = -12; loser <= 0; ++loser)
	{
		for (int8_t winner = 1; winner <= 30; ++winner)
		{
			CAPTURE(static_cast<int>(loser), static_cast<int>(winner));
			CHECK(sim::CheckRound({winner, loser}) == sim::OUTCOME::FIRST_WINS);
			CHECK(sim::CheckRound({loser, winner}) == sim::OUTCOME::SECOND_WINS);
		}
	}
};

TEST_CASE("If both are at 0 HP or below, the player with more HP wins")
{
	CHECK(sim::CheckRound({-1, -4}) == sim::OUTCOME::FIRST_WINS);
	CHECK(sim::CheckRound({-4, -1}) == sim::OUTCOME::SECOND_WINS);

	for (int8_t first = -12; first <= 0; ++first)
	{
		for (int8_t second = -12; second <= 0; ++second)
		{
			if (first == second) continue;

			CAPTURE(static_cast<int>(first), static_cast<int>(second));
			CHECK(sim::CheckRound({first, second}) == (first > second ? sim::OUTCOME::FIRST_WINS : sim::OUTCOME::SECOND_WINS));
		}
	}
};

TEST_CASE("If both are at the same HP at 0 or below, sudden death is played")
{
	for (int8_t hp = -12; hp <= 0; ++hp)
	{
		CAPTURE(static_cast<int>(hp));
		CHECK(sim::CheckRound({hp, hp}) == sim::OUTCOME::SUDDEN_DEATH);
	}
};
