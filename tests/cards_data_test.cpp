#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <catch2/catch_test_macros.hpp>
#include "sim/core.hpp"

namespace
{
	const std::string CARDS_PATH = std::string(GENESIS_DATA_DIR) + "/cards.json";

	std::string ReadFile(const std::string &path)
	{
		std::ifstream file(path);
		return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	};

	std::string WriteTemp(const std::string &text)
	{
		static int file_count = 0;
		const std::filesystem::path path = std::filesystem::temp_directory_path() / ("genesis_cards_" + std::to_string(file_count++) + ".json");
		std::ofstream file(path);
		file << text;
		return path.string();
	};

	std::string Replaced(std::string text, const std::string &from, const std::string &to)
	{
		const size_t start = text.find(from);
		REQUIRE(start != std::string::npos);
		return text.replace(start, from.size(), to);
	};
};

TEST_CASE("cards.json describes the same 52 cards as the rules")
{
	const sim::CardTable cards = LoadCards(CARDS_PATH);

	for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
	{
		CAPTURE(static_cast<int>(id));
		CHECK(cards[id].color == sim::CARDS[id].color);
		CHECK(cards[id].effect == sim::CARDS[id].effect);
		CHECK(cards[id].value == sim::CARDS[id].value);
	}
};

TEST_CASE("The built-in cards are data/cards.json as it is now")
{
	// If this fails, the build didn't regenerate the embedded copy after cards.json changed.
	const sim::CardTable from_file = LoadCards(CARDS_PATH);
	const sim::CardTable &built_in = BuiltInCards();

	for (uint8_t id = 0; id < sim::MAX_CARDS; ++id)
	{
		CAPTURE(static_cast<int>(id));
		CHECK(built_in[id].color == from_file[id].color);
		CHECK(built_in[id].effect == from_file[id].effect);
		CHECK(built_in[id].value == from_file[id].value);
	}
};

TEST_CASE("Loading cards fails loudly when the file is missing or wrong")
{
	const std::string text = ReadFile(CARDS_PATH);
	REQUIRE_FALSE(text.empty());

	CHECK_THROWS_AS(LoadCards(std::string(GENESIS_DATA_DIR) + "/missing.json"), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp("")), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp("{\"cards\": []}")), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, "\"id\": 7,", "\"id\": 8,"))), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, "\"color\": \"red\"", "\"color\": \"green\""))), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, "\"effect\": \"heal\"", "\"effect\": \"shield\""))), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, "\"value\": 3", "\"value\": three"))), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, ", \"value\": 3}", "}"))), std::runtime_error);
	CHECK_THROWS_AS(LoadCards(WriteTemp(Replaced(text, "\n\t]", ",\n\t\t{\"id\": 52, \"color\": \"red\", \"effect\": \"heal\", \"value\": 3}\n\t]"))), std::runtime_error);
	CHECK_NOTHROW(LoadCards(WriteTemp(text)));
};

TEST_CASE("The sim uses the card table it is given")
{
	sim::CardTable strong_attacks = sim::CARDS;

	for (sim::Card &card : strong_attacks)
	{
		if (card.effect == sim::EFFECT::ATTACK || card.effect == sim::EFFECT::PURE_ATTACK) card.value = 40;
	}

	int ended_in_first_round = 0;

	for (uint32_t seed = 0; seed < 200; ++seed)
	{
		sim::SimState state(strong_attacks, seed);
		REQUIRE(state.pick_class(0, sim::COLOR::RED));
		REQUIRE(state.pick_class(1, sim::COLOR::BLACK));

		for (uint16_t step = 0; step < sim::STEPS_PER_ROUND; ++step) state.update();

		const sim::PlayerView view = state.get_view(0);
		const sim::RoundResult expected = sim::ResolveRound(
			strong_attacks,
			view.last_result.played,
			{sim::COLOR::RED, sim::COLOR::BLACK},
			{sim::MAX_HP, sim::MAX_HP},
			1);

		REQUIRE(view.last_result.damage == expected.damage);
		REQUIRE(view.last_result.hp == expected.hp);
		if (view.phase == sim::PHASE::OVER) ++ended_in_first_round;
	}

	CHECK(ended_in_first_round > 0);
};
