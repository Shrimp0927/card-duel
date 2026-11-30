#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "sim/sim_state.hpp"

namespace
{
	const std::array<sim::COLOR, 2> COLORS = {sim::COLOR::RED, sim::COLOR::BLACK};
	const std::array<uint8_t, sim::MAX_PLAYERS> PLAYERS = {0, 1};

	sim::SimState StartGame(uint32_t seed, sim::COLOR first = sim::COLOR::RED, sim::COLOR second = sim::COLOR::BLACK)
	{
		sim::SimState state(sim::CARDS, seed);
		REQUIRE(state.pick_class(0, first));
		REQUIRE(state.pick_class(1, second));
		return state;
	};

	void Advance(sim::SimState &state, uint32_t steps)
	{
		for (uint32_t step = 0; step < steps; ++step) state.update();
	};

	// Let the clock run out on the current round, then wait out the break, so the next round
	// (if any) is accepting moves.
	void PlayOutRound(sim::SimState &state)
	{
		Advance(state, sim::STEPS_PER_ROUND);
		if (state.get_view(0).phase == sim::PHASE::BREAK) Advance(state, sim::BREAK_STEPS);
	};

	std::vector<uint8_t> Hand(const sim::SimState &state, uint8_t player)
	{
		const sim::Player &target = state.get_player(player);
		return std::vector<uint8_t>(target.cards.begin(), target.cards.begin() + sim::HAND_SIZE);
	};

	std::vector<uint8_t> Deck(const sim::SimState &state, uint8_t player)
	{
		const sim::Player &target = state.get_player(player);
		return std::vector<uint8_t>(target.cards.begin() + sim::HAND_SIZE, target.cards.end());
	};

	bool Contains(const std::vector<uint8_t> &cards, uint8_t card)
	{
		return std::find(cards.begin(), cards.end(), card) != cards.end();
	};

	size_t IndexOf(const std::vector<uint8_t> &cards, uint8_t card)
	{
		return std::find(cards.begin(), cards.end(), card) - cards.begin();
	};

	bool HasFullDeck(const sim::SimState &state, uint8_t player)
	{
		std::array<uint8_t, sim::MAX_CARDS> cards = state.get_player(player).cards;
		std::sort(cards.begin(), cards.end());

		for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
		{
			if (cards[id] != id) return false;
		}

		return true;
	};

	bool SelectCard(sim::SimState &state, uint8_t player, uint8_t card)
	{
		return state.select_card(player, static_cast<uint8_t>(IndexOf(Hand(state, player), card)));
	};

	void CheckSpread(const std::vector<int> &counts, int low, int high)
	{
		for (size_t index = 0; index < counts.size(); ++index)
		{
			CAPTURE(index, counts[index]);
			CHECK(counts[index] >= low);
			CHECK(counts[index] <= high);
		}
	};
};

TEST_CASE("The game waits until both players have picked a class")
{
	sim::SimState state(sim::CARDS, 1);

	CHECK(state.get_view(0).phase == sim::PHASE::CLASS);

	for (uint8_t player : PLAYERS)
	{
		CHECK_FALSE(state.announce_card(player, 0));
		CHECK_FALSE(state.swap_card(player, 0));
		CHECK_FALSE(state.select_card(player, 0));
		CHECK_FALSE(state.clear_selection(player));
	}

	Advance(state, 1000);
	CHECK(state.get_view(0).phase == sim::PHASE::CLASS);
	CHECK(state.get_view(0).round == 1);
	CHECK(state.get_view(0).steps_left == sim::STEPS_PER_ROUND);

	CHECK(state.pick_class(0, sim::COLOR::RED));
	CHECK(state.get_view(0).phase == sim::PHASE::CLASS);
	CHECK_FALSE(state.announce_card(0, 0));

	CHECK(state.pick_class(1, sim::COLOR::BLACK));
	CHECK(state.get_view(0).phase == sim::PHASE::ROUND);
	CHECK(state.get_view(1).phase == sim::PHASE::ROUND);
};

TEST_CASE("Each player openly picks red or black, and both may pick the same class")
{
	for (sim::COLOR first : COLORS)
	{
		for (sim::COLOR second : COLORS)
		{
			sim::SimState state(sim::CARDS, 2);

			CHECK_FALSE(state.get_view(1).opponent_has_class);
			CHECK(state.pick_class(0, first));
			CHECK(state.get_view(0).has_class);
			CHECK(state.get_view(1).opponent_has_class);
			CHECK(state.get_view(1).opponent_color == first);
			CHECK_FALSE(state.get_view(0).opponent_has_class);

			CHECK(state.pick_class(1, second));
			CHECK(state.get_view(0).color == first);
			CHECK(state.get_view(0).opponent_color == second);
			CHECK(state.get_view(1).color == second);
			CHECK(state.get_view(1).opponent_color == first);
		}
	}
};

TEST_CASE("A class can't be changed once picked")
{
	sim::SimState state(sim::CARDS, 3);

	CHECK(state.pick_class(0, sim::COLOR::BLACK));
	CHECK_FALSE(state.pick_class(0, sim::COLOR::RED));
	CHECK(state.get_view(0).color == sim::COLOR::BLACK);
	CHECK_FALSE(state.pick_class(2, sim::COLOR::RED));

	CHECK(state.pick_class(1, sim::COLOR::RED));
	CHECK_FALSE(state.pick_class(1, sim::COLOR::BLACK));
	CHECK_FALSE(state.pick_class(0, sim::COLOR::RED));
	CHECK(state.get_view(1).color == sim::COLOR::RED);
};

TEST_CASE("Each player starts with 30 HP and 7 cards drawn from their own shuffled 52-card deck")
{
	for (uint32_t seed = 0; seed < 200; ++seed)
	{
		CAPTURE(seed);
		const sim::SimState state = StartGame(seed);

		for (uint8_t player : PLAYERS)
		{
			const sim::PlayerView view = state.get_view(player);
			std::vector<uint8_t> hand(view.hand.begin(), view.hand.end());

			CHECK(view.hp == 30);
			CHECK(view.opponent_hp == 30);
			CHECK(view.round == 1);
			CHECK(view.steps_left == sim::STEPS_PER_ROUND);
			CHECK(view.drawn == 7);
			CHECK(view.selected == 0);
			CHECK(view.announced == sim::NO_CARD);
			CHECK(view.opponent_announced == sim::NO_CARD);
			CHECK_FALSE(view.swapped);
			CHECK(view.winner == sim::NO_PLAYER);
			CHECK(view.last_result.played[0][0] == sim::NO_CARD);
			CHECK(hand == Hand(state, player));
			CHECK(Deck(state, player).size() == 45);
			CHECK(HasFullDeck(state, player));

			std::sort(hand.begin(), hand.end());
			CHECK(std::adjacent_find(hand.begin(), hand.end()) == hand.end());
		}
	}
};

TEST_CASE("Each deck is shuffled, so every card is equally likely to be in the opening hand")
{
	const int games = 4000;
	std::vector<int> counts(sim::MAX_CARDS, 0);
	int same_hands = 0;

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		const sim::SimState state = StartGame(seed);

		for (uint8_t card : Hand(state, 0)) ++counts[card];
		if (Hand(state, 0) == Hand(state, 1)) ++same_hands;
	}

	CheckSpread(counts, 430, 650);
	CHECK(same_hands == 0);
};

TEST_CASE("Nothing can be done before announcing")
{
	sim::SimState state = StartGame(4);

	for (uint8_t player : PLAYERS)
	{
		for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
		{
			CHECK_FALSE(state.swap_card(player, hand_index));
			CHECK_FALSE(state.select_card(player, hand_index));
		}

		CHECK(state.get_view(player).selected == 0);
		CHECK_FALSE(state.get_view(player).swapped);
	}
};

TEST_CASE("At setup a player announces 1 of the 7 cards they drew, and the opponent sees it")
{
	for (uint8_t player : PLAYERS)
	{
		for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
		{
			CAPTURE(static_cast<int>(player), static_cast<int>(hand_index));
			sim::SimState state = StartGame(5);
			const std::vector<uint8_t> hand = Hand(state, player);
			const uint8_t opponent = 1 - player;

			CHECK(state.announce_card(player, hand_index));
			CHECK(state.get_view(player).announced == hand[hand_index]);
			CHECK(state.get_view(opponent).opponent_announced == hand[hand_index]);
			CHECK(state.get_view(opponent).announced == sim::NO_CARD);
			CHECK(Hand(state, player) == hand);
		}
	}
};

TEST_CASE("Only one card is announced per round, and it must be a card in the hand")
{
	sim::SimState state = StartGame(6);
	const std::vector<uint8_t> hand = Hand(state, 0);

	CHECK_FALSE(state.announce_card(0, sim::HAND_SIZE));
	CHECK_FALSE(state.announce_card(0, 255));
	CHECK_FALSE(state.announce_card(2, 0));
	CHECK(state.get_view(0).announced == sim::NO_CARD);

	CHECK(state.announce_card(0, 3));

	for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
	{
		CHECK_FALSE(state.announce_card(0, hand_index));
	}

	CHECK(state.get_view(0).announced == hand[3]);
};

TEST_CASE("After a refill a player announces 1 of the 2 cards they just drew")
{
	for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
	{
		CAPTURE(static_cast<int>(hand_index));
		sim::SimState state = StartGame(7);
		PlayOutRound(state);
		const std::vector<uint8_t> hand = Hand(state, 0);

		REQUIRE(state.get_view(0).round == 2);
		CHECK(state.get_view(0).drawn == 2);
		CHECK(state.get_view(0).announced == sim::NO_CARD);
		CHECK(state.get_view(1).opponent_announced == sim::NO_CARD);

		if (hand_index < 2)
		{
			CHECK(state.announce_card(0, hand_index));
			CHECK(state.get_view(1).opponent_announced == hand[hand_index]);
		}
		else
		{
			CHECK_FALSE(state.announce_card(0, hand_index));
			CHECK(state.get_view(1).opponent_announced == sim::NO_CARD);
		};
	}
};

TEST_CASE("An announced card is a normal card that can be played")
{
	for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
	{
		CAPTURE(static_cast<int>(hand_index));
		sim::SimState state = StartGame(8);
		const std::vector<uint8_t> hand = Hand(state, 0);
		const uint8_t announced = hand[hand_index];
		const uint8_t other = hand[(hand_index + 1) % sim::HAND_SIZE];

		REQUIRE(state.announce_card(0, hand_index));
		CHECK(SelectCard(state, 0, announced));
		CHECK(SelectCard(state, 0, other));
		PlayOutRound(state);

		CHECK(state.get_view(0).last_result.played[0][0] == announced);
		CHECK(state.get_view(0).last_result.played[0][1] == other);
	}
};

TEST_CASE("An announced card doesn't have to be played and stays in the hand")
{
	for (uint32_t seed = 0; seed < 50; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);
		const std::vector<uint8_t> hand = Hand(state, 0);

		REQUIRE(state.announce_card(0, 6));
		CHECK(SelectCard(state, 0, hand[0]));
		CHECK(SelectCard(state, 0, hand[1]));
		PlayOutRound(state);

		CHECK(Hand(state, 0)[6] == hand[6]);
	}
};

TEST_CASE("A player who has not announced after 2 seconds announces a random card they just drew")
{
	CHECK(sim::ANNOUNCE_STEPS == 2 * 30);

	std::vector<int> setup_counts(sim::HAND_SIZE, 0);
	std::vector<int> refill_counts(sim::PLAY_SIZE, 0);
	const int games = 3500;

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		sim::SimState state = StartGame(seed);
		std::vector<uint8_t> hand = Hand(state, 0);
		const std::vector<uint8_t> opponent_hand = Hand(state, 1);

		REQUIRE(state.announce_card(1, 2));
		Advance(state, sim::ANNOUNCE_STEPS - 1);
		REQUIRE(state.get_view(0).announced == sim::NO_CARD);
		REQUIRE(state.get_view(1).opponent_announced == sim::NO_CARD);

		Advance(state, 1);
		REQUIRE(Contains(hand, state.get_view(0).announced));
		REQUIRE(state.get_view(1).opponent_announced == state.get_view(0).announced);
		REQUIRE(state.get_view(1).announced == opponent_hand[2]);
		REQUIRE(Hand(state, 0) == hand);
		REQUIRE(state.select_card(0, 0));
		++setup_counts[IndexOf(hand, state.get_view(0).announced)];

		Advance(state, sim::STEPS_PER_ROUND - sim::ANNOUNCE_STEPS + sim::BREAK_STEPS);
		REQUIRE(state.get_view(0).round == 2);
		REQUIRE(state.get_view(0).phase == sim::PHASE::ROUND);
		hand = Hand(state, 0);
		Advance(state, sim::ANNOUNCE_STEPS);
		REQUIRE(IndexOf(hand, state.get_view(0).announced) < sim::PLAY_SIZE);
		++refill_counts[IndexOf(hand, state.get_view(0).announced)];
	}

	CheckSpread(setup_counts, 380, 620);
	CheckSpread(refill_counts, 1550, 1950);
};

TEST_CASE("The opponent is not told when an announced card is later swapped away")
{
	for (uint32_t seed = 0; seed < 50; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);
		const uint8_t announced = Hand(state, 0)[6];

		REQUIRE(state.announce_card(0, 6));
		REQUIRE(state.select_card(0, 0));
		REQUIRE(state.select_card(0, 1));
		PlayOutRound(state);
		REQUIRE(Hand(state, 0)[6] == announced);

		const uint8_t next_announced = Hand(state, 0)[0];
		REQUIRE(state.announce_card(0, 0));
		const sim::PlayerView before = state.get_view(1);

		CHECK(state.swap_card(0, 6));
		CHECK_FALSE(Contains(Hand(state, 0), announced));

		const sim::PlayerView after = state.get_view(1);
		CHECK(after.opponent_announced == next_announced);
		CHECK(after.opponent_announced == before.opponent_announced);
		CHECK(after.hand == before.hand);
		CHECK(after.opponent_hp == before.opponent_hp);
	}
};

TEST_CASE("The announced card can't be swapped")
{
	for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
	{
		CAPTURE(static_cast<int>(hand_index));
		sim::SimState state = StartGame(9);
		const std::vector<uint8_t> hand = Hand(state, 0);

		REQUIRE(state.announce_card(0, hand_index));
		CHECK_FALSE(state.swap_card(0, hand_index));
		CHECK(Hand(state, 0) == hand);
		CHECK_FALSE(state.get_view(0).swapped);
	}
};

TEST_CASE("Cards already picked to play can't be swapped")
{
	sim::SimState state = StartGame(10);
	const std::vector<uint8_t> hand = Hand(state, 0);

	REQUIRE(state.announce_card(0, 6));
	REQUIRE(SelectCard(state, 0, hand[3]));
	CHECK_FALSE(state.swap_card(0, 0));
	REQUIRE(SelectCard(state, 0, hand[4]));
	CHECK_FALSE(state.swap_card(0, 0));
	CHECK_FALSE(state.swap_card(0, 1));

	CHECK(Hand(state, 0)[0] == hand[3]);
	CHECK(Hand(state, 0)[1] == hand[4]);
	CHECK(state.swap_card(0, 2));
	CHECK(Hand(state, 0)[0] == hand[3]);
	CHECK(Hand(state, 0)[1] == hand[4]);
};

TEST_CASE("A swap must name a card in the hand")
{
	sim::SimState state = StartGame(11);

	REQUIRE(state.announce_card(0, 0));
	CHECK_FALSE(state.swap_card(0, sim::HAND_SIZE));
	CHECK_FALSE(state.swap_card(0, 51));
	CHECK_FALSE(state.swap_card(0, 255));
	CHECK_FALSE(state.swap_card(2, 1));
	CHECK_FALSE(state.get_view(0).swapped);
};

TEST_CASE("A player may swap only once per round")
{
	sim::SimState state = StartGame(12);

	for (uint16_t round = 1; round <= 5; ++round)
	{
		CAPTURE(round);
		REQUIRE(state.get_view(0).round == round);
		REQUIRE(state.announce_card(0, 0));
		CHECK(state.swap_card(0, 5));
		CHECK(state.get_view(0).swapped);

		for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
		{
			CHECK_FALSE(state.swap_card(0, hand_index));
		}

		PlayOutRound(state);
		if (state.get_view(0).phase != sim::PHASE::ROUND) break;
		CHECK_FALSE(state.get_view(0).swapped);
	}
};

TEST_CASE("A swap discards 1 hand card into the deck and draws 1 replacement from the deck")
{
	for (uint32_t seed = 0; seed < 100; ++seed)
	{
		for (uint8_t hand_index = 1; hand_index < sim::HAND_SIZE; ++hand_index)
		{
			CAPTURE(seed, static_cast<int>(hand_index));
			sim::SimState state = StartGame(seed);
			const std::vector<uint8_t> hand = Hand(state, 0);
			const std::vector<uint8_t> deck = Deck(state, 0);
			const std::vector<uint8_t> opponent_cards = Hand(state, 1);

			REQUIRE(state.announce_card(0, 0));
			REQUIRE(state.swap_card(0, hand_index));

			const std::vector<uint8_t> new_hand = Hand(state, 0);
			const std::vector<uint8_t> new_deck = Deck(state, 0);

			CHECK(new_hand[hand_index] != hand[hand_index]);
			CHECK(Contains(deck, new_hand[hand_index]));
			CHECK_FALSE(Contains(new_deck, new_hand[hand_index]));
			CHECK(Contains(new_deck, hand[hand_index]));
			CHECK_FALSE(Contains(new_hand, hand[hand_index]));
			CHECK(new_hand[hand_index] != state.get_view(0).announced);
			CHECK(HasFullDeck(state, 0));
			CHECK(Hand(state, 1) == opponent_cards);

			for (uint8_t other = 0; other < sim::HAND_SIZE; ++other)
			{
				if (other != hand_index) CHECK(new_hand[other] == hand[other]);
			}
		}
	}
};

TEST_CASE("The swap replacement is chosen at random from the whole deck")
{
	const int games = 9000;
	std::vector<int> counts(sim::MAX_CARDS - sim::HAND_SIZE, 0);

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		sim::SimState state = StartGame(seed);
		const std::vector<uint8_t> deck = Deck(state, 0);

		REQUIRE(state.announce_card(0, 0));
		REQUIRE(state.swap_card(0, 4));
		++counts[IndexOf(deck, Hand(state, 0)[4])];
	}

	CheckSpread(counts, 120, 280);
};

TEST_CASE("The swap replacement is not announced")
{
	for (uint32_t seed = 0; seed < 100; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);
		const uint8_t announced = Hand(state, 0)[2];

		REQUIRE(state.announce_card(0, 2));
		REQUIRE(state.swap_card(0, 5));

		CHECK(state.get_view(0).announced == announced);
		CHECK(state.get_view(1).opponent_announced == announced);
		CHECK(state.get_view(1).opponent_announced != Hand(state, 0)[5]);
	}
};

TEST_CASE("The swapped card is shuffled back into the deck and can be drawn again")
{
	const int games = 6000;
	int redrawn = 0;

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		sim::SimState state = StartGame(seed);
		const uint8_t swapped = Hand(state, 0)[6];

		REQUIRE(state.announce_card(0, 0));
		REQUIRE(state.swap_card(0, 6));
		REQUIRE(Contains(Deck(state, 0), swapped));
		PlayOutRound(state);

		if (Contains(Hand(state, 0), swapped)) ++redrawn;
	}

	CHECK(redrawn >= 175);
	CHECK(redrawn <= 335);
};

TEST_CASE("A player plays exactly the 2 cards they pick")
{
	for (uint8_t first = 0; first < sim::HAND_SIZE; ++first)
	{
		for (uint8_t second = 0; second < sim::HAND_SIZE; ++second)
		{
			if (first == second) continue;

			CAPTURE(static_cast<int>(first), static_cast<int>(second));
			sim::SimState state = StartGame(13);
			const std::vector<uint8_t> hand = Hand(state, 1);

			REQUIRE(state.announce_card(1, 0));
			CHECK(SelectCard(state, 1, hand[first]));
			CHECK(state.get_view(1).selected == 1);
			CHECK(SelectCard(state, 1, hand[second]));
			CHECK(state.get_view(1).selected == 2);

			for (uint8_t hand_index = 0; hand_index < sim::HAND_SIZE; ++hand_index)
			{
				CHECK_FALSE(state.select_card(1, hand_index));
			}

			PlayOutRound(state);
			CHECK(state.get_view(1).last_result.played[1][0] == hand[first]);
			CHECK(state.get_view(1).last_result.played[1][1] == hand[second]);
		}
	}
};

TEST_CASE("The same card can't be picked twice, and a pick must name a card in the hand")
{
	sim::SimState state = StartGame(14);

	REQUIRE(state.announce_card(0, 0));
	CHECK_FALSE(state.select_card(0, sim::HAND_SIZE));
	CHECK_FALSE(state.select_card(0, 255));
	CHECK_FALSE(state.select_card(2, 0));
	CHECK(state.select_card(0, 3));
	CHECK_FALSE(state.select_card(0, 0));
	CHECK(state.get_view(0).selected == 1);
};

TEST_CASE("Picks can be cleared and made again before the round ends")
{
	sim::SimState state = StartGame(15);
	const std::vector<uint8_t> hand = Hand(state, 0);

	REQUIRE(state.announce_card(0, 0));
	REQUIRE(SelectCard(state, 0, hand[5]));
	REQUIRE(SelectCard(state, 0, hand[6]));
	CHECK(state.clear_selection(0));
	CHECK(state.get_view(0).selected == 0);

	std::vector<uint8_t> sorted_hand = Hand(state, 0);
	std::vector<uint8_t> sorted_before = hand;
	std::sort(sorted_hand.begin(), sorted_hand.end());
	std::sort(sorted_before.begin(), sorted_before.end());
	CHECK(sorted_hand == sorted_before);

	CHECK(SelectCard(state, 0, hand[1]));
	CHECK(SelectCard(state, 0, hand[2]));
	PlayOutRound(state);
	CHECK(state.get_view(0).last_result.played[0][0] == hand[1]);
	CHECK(state.get_view(0).last_result.played[0][1] == hand[2]);
};

TEST_CASE("Both players' cards are revealed together when the round ends")
{
	for (uint32_t seed = 0; seed < 50; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);
		const std::vector<uint8_t> first_hand = Hand(state, 0);
		const std::vector<uint8_t> second_hand = Hand(state, 1);

		REQUIRE(state.announce_card(0, 0));
		REQUIRE(state.announce_card(1, 0));
		REQUIRE(SelectCard(state, 0, first_hand[2]));
		REQUIRE(SelectCard(state, 0, first_hand[4]));
		REQUIRE(SelectCard(state, 1, second_hand[6]));
		REQUIRE(SelectCard(state, 1, second_hand[1]));

		Advance(state, sim::STEPS_PER_ROUND - 1);
		for (uint8_t player : PLAYERS)
		{
			const sim::PlayerView view = state.get_view(player);
			CHECK(view.last_result.played[0][0] == sim::NO_CARD);
			CHECK(view.last_result.played[0][1] == sim::NO_CARD);
			CHECK(view.last_result.played[1][0] == sim::NO_CARD);
			CHECK(view.last_result.played[1][1] == sim::NO_CARD);
		}

		Advance(state, 1);
		for (uint8_t player : PLAYERS)
		{
			const sim::PlayerView view = state.get_view(player);
			CHECK(view.last_result.played[0][0] == first_hand[2]);
			CHECK(view.last_result.played[0][1] == first_hand[4]);
			CHECK(view.last_result.played[1][0] == second_hand[6]);
			CHECK(view.last_result.played[1][1] == second_hand[1]);
		}
	}
};

TEST_CASE("Each player has 8 seconds to pick")
{
	CHECK(sim::STEPS_PER_ROUND == 8 * 30);

	sim::SimState state = StartGame(16);

	for (uint16_t round = 1; round <= 3; ++round)
	{
		CAPTURE(round);

		for (uint16_t step = 0; step < sim::STEPS_PER_ROUND; ++step)
		{
			REQUIRE(state.get_view(0).phase == sim::PHASE::ROUND);
			REQUIRE(state.get_view(0).round == round);
			REQUIRE(state.get_view(0).steps_left == sim::STEPS_PER_ROUND - step);
			state.update();
		}
		if (state.get_view(0).phase == sim::PHASE::OVER) return;

		// The 2 s break: already numbered as the next round, counting down to its start.
		for (uint16_t step = 0; step < sim::BREAK_STEPS; ++step)
		{
			REQUIRE(state.get_view(0).phase == sim::PHASE::BREAK);
			REQUIRE(state.get_view(0).round == round + 1);
			REQUIRE(state.get_view(0).steps_left == sim::BREAK_STEPS - step);
			state.update();
		}

		CHECK(state.get_view(0).phase == sim::PHASE::ROUND);
		CHECK(state.get_view(0).round == round + 1);
		CHECK(state.get_view(0).steps_left == sim::STEPS_PER_ROUND);
	}
};

TEST_CASE("There is a 2 second break between rounds where no moves are accepted")
{
	CHECK(sim::BREAK_STEPS == 2 * 30);

	for (uint32_t seed = 0; seed < 50; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);
		REQUIRE(state.announce_card(0, 0));
		Advance(state, sim::STEPS_PER_ROUND);
		if (state.get_view(0).phase == sim::PHASE::OVER) continue;

		const sim::PlayerView resolved = state.get_view(0);
		REQUIRE(resolved.phase == sim::PHASE::BREAK);
		REQUIRE(resolved.last_result.played[0][0] != sim::NO_CARD); // the result is already out
		REQUIRE(resolved.drawn == sim::PLAY_SIZE);                  // and the next hand dealt

		const std::vector<uint8_t> hand = Hand(state, 0);
		for (uint8_t player : PLAYERS)
		{
			CHECK_FALSE(state.announce_card(player, 0));
			CHECK_FALSE(state.swap_card(player, 3));
			CHECK_FALSE(state.select_card(player, 3));
			CHECK_FALSE(state.clear_selection(player));
		}

		// Nobody is auto-announced during the break, however long it has run.
		Advance(state, sim::BREAK_STEPS - 1);
		CHECK(state.get_view(0).phase == sim::PHASE::BREAK);
		CHECK(state.get_view(0).announced == sim::NO_CARD);
		CHECK(state.get_view(1).announced == sim::NO_CARD);
		CHECK(Hand(state, 0) == hand);

		// Then the round starts with its full clock and full announce window.
		Advance(state, 1);
		CHECK(state.get_view(0).phase == sim::PHASE::ROUND);
		CHECK(state.get_view(0).steps_left == sim::STEPS_PER_ROUND);
		Advance(state, sim::ANNOUNCE_STEPS - 1);
		CHECK(state.get_view(0).announced == sim::NO_CARD);
		CHECK(state.announce_card(0, 1));
		CHECK(state.get_view(0).announced == hand[1]);
	}
};

TEST_CASE("If time runs out, selected cards are played and the rest are chosen from the hand")
{
	for (uint32_t seed = 0; seed < 300; ++seed)
	{
		for (uint8_t selected = 0; selected <= sim::PLAY_SIZE; ++selected)
		{
			CAPTURE(seed, static_cast<int>(selected));
			sim::SimState state = StartGame(seed);
			const std::vector<uint8_t> hand = Hand(state, 0);

			REQUIRE(state.announce_card(0, 0));
			if (selected >= 1) REQUIRE(SelectCard(state, 0, hand[5]));
			if (selected >= 2) REQUIRE(SelectCard(state, 0, hand[3]));
			PlayOutRound(state);

			const std::array<uint8_t, sim::PLAY_SIZE> played = state.get_view(0).last_result.played[0];
			CHECK(Contains(hand, played[0]));
			CHECK(Contains(hand, played[1]));
			CHECK(played[0] != played[1]);
			if (selected >= 1) CHECK(played[0] == hand[5]);
			if (selected >= 2) CHECK(played[1] == hand[3]);
		}
	}
};

TEST_CASE("Cards chosen for a player who ran out of time are random")
{
	const int games = 7000;
	std::vector<int> counts(sim::HAND_SIZE, 0);

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		sim::SimState state = StartGame(seed);
		const std::vector<uint8_t> hand = Hand(state, 1);

		PlayOutRound(state);

		for (uint8_t card : state.get_view(1).last_result.played[1])
		{
			REQUIRE(Contains(hand, card));
			++counts[IndexOf(hand, card)];
		}
	}

	CheckSpread(counts, 1800, 2200);
};

TEST_CASE("After a round the 2 played cards return to the deck and the hand is refilled to 7")
{
	for (uint32_t seed = 0; seed < 300; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);

		for (uint8_t player : PLAYERS)
		{
			REQUIRE(state.announce_card(player, 3));
			REQUIRE(state.swap_card(player, 6));
			REQUIRE(state.select_card(player, 4));
			REQUIRE(state.select_card(player, 5));
		}

		const std::array<std::vector<uint8_t>, 2> hands = {Hand(state, 0), Hand(state, 1)};
		const std::array<std::vector<uint8_t>, 2> decks = {Deck(state, 0), Deck(state, 1)};

		PlayOutRound(state);
		if (state.get_view(0).phase != sim::PHASE::ROUND) continue;

		for (uint8_t player : PLAYERS)
		{
			const std::vector<uint8_t> hand = Hand(state, player);
			const sim::PlayerView view = state.get_view(player);
			std::vector<uint8_t> sorted_hand = hand;
			std::sort(sorted_hand.begin(), sorted_hand.end());

			CHECK(std::adjacent_find(sorted_hand.begin(), sorted_hand.end()) == sorted_hand.end());
			CHECK(HasFullDeck(state, player));
			CHECK(Deck(state, player).size() == 45);
			CHECK(view.drawn == 2);
			CHECK(view.selected == 0);
			CHECK(view.announced == sim::NO_CARD);
			CHECK_FALSE(view.swapped);
			CHECK(view.last_result.played[player][0] == hands[player][0]);
			CHECK(view.last_result.played[player][1] == hands[player][1]);

			for (uint8_t kept = sim::PLAY_SIZE; kept < sim::HAND_SIZE; ++kept)
			{
				CHECK(hand[kept] == hands[player][kept]);
			}

			for (uint8_t drawn = 0; drawn < sim::PLAY_SIZE; ++drawn)
			{
				const bool from_deck = Contains(decks[player], hand[drawn]);
				const bool from_played = hand[drawn] == hands[player][0] || hand[drawn] == hands[player][1];
				CHECK((from_deck || from_played));
			}
		}
	}
};

TEST_CASE("Refill cards are drawn at random from the deck with the played cards shuffled back in")
{
	const int games = 9400;
	const size_t pool_size = sim::MAX_CARDS - sim::HAND_SIZE + sim::PLAY_SIZE;
	std::vector<int> first_counts(pool_size, 0);
	std::vector<int> second_counts(pool_size, 0);

	for (uint32_t seed = 0; seed < games; ++seed)
	{
		sim::SimState state = StartGame(seed);
		Advance(state, sim::STEPS_PER_ROUND - 1);

		std::vector<uint8_t> pool = Deck(state, 0);
		const std::vector<uint8_t> hand = Hand(state, 0);
		state.update();
		if (state.get_view(0).phase == sim::PHASE::OVER) continue;

		const std::array<uint8_t, sim::PLAY_SIZE> played = state.get_view(0).last_result.played[0];
		pool.insert(pool.begin(), played.begin(), played.end());
		REQUIRE(Contains(hand, played[0]));
		REQUIRE(Contains(pool, Hand(state, 0)[0]));
		REQUIRE(Contains(pool, Hand(state, 0)[1]));
		++first_counts[IndexOf(pool, Hand(state, 0)[0])];
		++second_counts[IndexOf(pool, Hand(state, 0)[1])];
	}

	CheckSpread(first_counts, 120, 280);
	CheckSpread(second_counts, 120, 280);
};

TEST_CASE("Every round of a full game follows the resolve and winning rules")
{
	std::mt19937 moves(11);
	std::array<int, sim::MAX_PLAYERS> wins = {};
	int sudden_deaths = 0;
	int late_rounds = 0;

	for (uint32_t seed = 0; seed < 3000; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed, COLORS[moves() % 2], COLORS[moves() % 2]);

		for (uint16_t rounds = 0; state.get_view(0).phase == sim::PHASE::ROUND; ++rounds)
		{
			REQUIRE(rounds < 1000);

			for (uint8_t player : PLAYERS)
			{
				if (moves() % 4 != 0) state.announce_card(player, moves() % sim::HAND_SIZE);
				if (moves() % 2 != 0) state.swap_card(player, moves() % sim::HAND_SIZE);
				if (moves() % 3 != 0) state.select_card(player, moves() % sim::HAND_SIZE);
				if (moves() % 3 != 0) state.select_card(player, moves() % sim::HAND_SIZE);
				if (moves() % 9 == 0) state.clear_selection(player);
			}

			const sim::PlayerView before = state.get_view(0);
			PlayOutRound(state);
			const sim::PlayerView after = state.get_view(0);
			const sim::PlayerView opponent_after = state.get_view(1);

			const sim::RoundResult expected = sim::ResolveRound(
				sim::CARDS,
				after.last_result.played,
				{before.color, before.opponent_color},
				{before.hp, before.opponent_hp},
				before.round);
			const sim::OUTCOME outcome = sim::CheckRound(expected.hp);

			REQUIRE(after.last_result.damage == expected.damage);
			REQUIRE(after.last_result.healed == expected.healed);
			REQUIRE(after.last_result.hp == expected.hp);
			REQUIRE(opponent_after.last_result.played == after.last_result.played);
			REQUIRE(opponent_after.hp == after.opponent_hp);
			REQUIRE(opponent_after.opponent_hp == after.hp);
			REQUIRE(HasFullDeck(state, 0));
			REQUIRE(HasFullDeck(state, 1));
			if (before.round >= sim::LATE_ROUND) ++late_rounds;

			if (outcome == sim::OUTCOME::CONTINUE)
			{
				REQUIRE(after.phase == sim::PHASE::ROUND);
				REQUIRE(after.round == before.round + 1);
				REQUIRE(after.winner == sim::NO_PLAYER);
				REQUIRE(after.hp == expected.hp[0]);
				REQUIRE(after.opponent_hp == expected.hp[1]);
			}
			else if (outcome == sim::OUTCOME::SUDDEN_DEATH)
			{
				REQUIRE(after.phase == sim::PHASE::ROUND);
				REQUIRE(after.round == before.round + 1);
				REQUIRE(after.winner == sim::NO_PLAYER);
				REQUIRE(after.hp == 1);
				REQUIRE(after.opponent_hp == 1);
				++sudden_deaths;
			}
			else
			{
				const uint8_t winner = outcome == sim::OUTCOME::FIRST_WINS ? 0 : 1;
				REQUIRE(after.phase == sim::PHASE::OVER);
				REQUIRE(opponent_after.phase == sim::PHASE::OVER);
				REQUIRE(after.winner == winner);
				REQUIRE(opponent_after.winner == winner);
				REQUIRE(after.hp == expected.hp[0]);
				REQUIRE(after.opponent_hp == expected.hp[1]);
				++wins[winner];
			};
		}
	}

	CHECK(wins[0] > 0);
	CHECK(wins[1] > 0);
	CHECK(wins[0] + wins[1] == 3000);
	CHECK(sudden_deaths > 0);
	CHECK(late_rounds > 0);
};

TEST_CASE("Nothing changes once the game is over")
{
	for (uint32_t seed = 0; seed < 50; ++seed)
	{
		CAPTURE(seed);
		sim::SimState state = StartGame(seed);

		for (uint16_t rounds = 0; state.get_view(0).phase == sim::PHASE::ROUND; ++rounds)
		{
			REQUIRE(rounds < 1000);
			PlayOutRound(state);
		}

		const sim::PlayerView before = state.get_view(0);
		const std::vector<uint8_t> hand = Hand(state, 0);

		for (uint8_t player : PLAYERS)
		{
			CHECK_FALSE(state.pick_class(player, sim::COLOR::RED));
			CHECK_FALSE(state.announce_card(player, 0));
			CHECK_FALSE(state.swap_card(player, 3));
			CHECK_FALSE(state.select_card(player, 3));
			CHECK_FALSE(state.clear_selection(player));
		}

		Advance(state, 1000);
		const sim::PlayerView after = state.get_view(0);

		CHECK(after.phase == sim::PHASE::OVER);
		CHECK(after.winner == before.winner);
		CHECK(after.round == before.round);
		CHECK(after.hp == before.hp);
		CHECK(after.opponent_hp == before.opponent_hp);
		CHECK(Hand(state, 0) == hand);
	}
};
