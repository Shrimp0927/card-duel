#include <cstdint>
#include <thread>
#include <vector>
#include <random>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <optional>
#include <string>
#include "sim/command_buffer.hpp"
#include "sim/core.hpp"
#include "sim/sim_state.hpp"

namespace
{
	sim::Command Make(uint8_t player, sim::CommandType type, uint8_t arg = 0)
	{
		return {player, type, arg};
	};

	std::vector<sim::Command> Drain(sim::CommandBuffer &buffer)
	{
		std::vector<sim::Command> out;
		buffer.drain([&out](const sim::Command &command) { out.push_back(command); });
		return out;
	};
};

TEST_CASE("command buffer drains in submit order")
{
	sim::CommandBuffer buffer;
	for (uint8_t i = 0; i < 5; ++i) REQUIRE(buffer.submit_command(Make(0, sim::CommandType::SelectCard, i)));

	const std::vector<sim::Command> drained = Drain(buffer);
	REQUIRE(drained.size() == 5);
	for (uint8_t i = 0; i < 5; ++i) CHECK(drained[i].arg == i);

	CHECK(Drain(buffer).empty());
}

TEST_CASE("command buffer rejects past capacity and recovers after drain")
{
	sim::CommandBuffer buffer;
	size_t accepted = 0;
	while (buffer.submit_command(Make(0, sim::CommandType::ClearSelection))) ++accepted;

	CHECK(accepted == 64);
	CHECK(Drain(buffer).size() == 64);
	CHECK(buffer.submit_command(Make(0, sim::CommandType::ClearSelection)));
}

TEST_CASE("command buffer accepts commands submitted during a drain for the next drain")
{
	sim::CommandBuffer buffer;
	REQUIRE(buffer.submit_command(Make(0, sim::CommandType::SelectCard, 1)));

	size_t first = 0;
	buffer.drain([&](const sim::Command &) {
		++first;
		REQUIRE(buffer.submit_command(Make(0, sim::CommandType::SelectCard, 2)));
	});

	CHECK(first == 1);
	const std::vector<sim::Command> second = Drain(buffer);
	REQUIRE(second.size() == 1);
	CHECK(second[0].arg == 2);
}

TEST_CASE("command buffer loses nothing with concurrent producers")
{
	sim::CommandBuffer buffer;
	constexpr int per_thread = 1000;
	size_t received = 0;
	int submitted[2] = {0, 0};

	{
		std::vector<std::jthread> producers;
		for (uint8_t player = 0; player < 2; ++player)
		{
			producers.emplace_back([&, player] {
				for (int i = 0; i < per_thread; ++i)
				{
					while (!buffer.submit_command(Make(player, sim::CommandType::ClearSelection))) std::this_thread::yield();
					++submitted[player];
				}
			});
		}

		while (received < 2 * per_thread)
		{
			buffer.drain([&](const sim::Command &) { ++received; });
			std::this_thread::yield();
		}
	}

	CHECK(received == 2 * per_thread);
	CHECK(submitted[0] == per_thread);
	CHECK(submitted[1] == per_thread);
}

TEST_CASE("apply dispatches each command type to its action")
{
	sim::SimState state(sim::CARDS, 7);

	CHECK_FALSE(state.apply(Make(0, sim::CommandType::PickClass, 2)));
	CHECK(state.apply(Make(0, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::BLACK))));
	CHECK_FALSE(state.apply(Make(0, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED))));
	CHECK(state.get_player(0).color == sim::COLOR::BLACK);

	CHECK_FALSE(state.apply(Make(0, sim::CommandType::SelectCard, 0)));
	CHECK(state.apply(Make(1, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED))));

	CHECK_FALSE(state.apply(Make(0, sim::CommandType::SelectCard, 0)));
	CHECK(state.apply(Make(0, sim::CommandType::AnnounceCard, 0)));
	const uint8_t announced = state.get_player(0).announced;
	CHECK(announced == state.get_player(0).cards[0]);

	CHECK(state.apply(Make(0, sim::CommandType::SwapCard, 1)));
	CHECK_FALSE(state.apply(Make(0, sim::CommandType::SwapCard, 2)));
	CHECK(state.get_player(0).swapped);

	CHECK(state.apply(Make(0, sim::CommandType::SelectCard, 3)));
	CHECK(state.get_player(0).selected == 1);
	CHECK(state.apply(Make(0, sim::CommandType::ClearSelection)));
	CHECK(state.get_player(0).selected == 0);

	CHECK_FALSE(state.apply(Make(5, sim::CommandType::ClearSelection)));
	CHECK_FALSE(state.apply(Make(0, static_cast<sim::CommandType>(99))));
}

TEST_CASE("sim loop applies submitted commands and publishes views")
{
	SimLoop loop(std::string(GENESIS_DATA_DIR) + "/cards.json");
	CHECK(loop.view(0).phase == sim::PHASE::CLASS);

	loop.start();
	REQUIRE(loop.submit(Make(0, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::BLACK))));
	REQUIRE(loop.submit(Make(1, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED))));

	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
	while (loop.view(0).phase != sim::PHASE::ROUND && std::chrono::steady_clock::now() < deadline)
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	const sim::PlayerView view = loop.view(0);
	CHECK(view.phase == sim::PHASE::ROUND);
	CHECK(view.color == sim::COLOR::BLACK);
	CHECK(view.opponent_color == sim::COLOR::RED);

	loop.stop();
	loop.start();
	CHECK(loop.view(0).phase == sim::PHASE::CLASS);
	loop.stop();
}

TEST_CASE("announce a random new card each round for 3 rounds")
{
	sim::SimState state(sim::CARDS, 1234);
	std::mt19937 rng(1234);
	REQUIRE(state.apply(Make(0, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED))));
	REQUIRE(state.apply(Make(1, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::BLACK))));

	for (uint16_t round = 1; round <= 3; ++round)
	{
		CAPTURE(round);
		const sim::PlayerView before = state.get_view(0);
		REQUIRE(before.round == round);
		REQUIRE(before.announced == sim::NO_CARD);

		// New cards are hand slots [0, drawn).
		const uint8_t slot = static_cast<uint8_t>(std::uniform_int_distribution<int>(0, before.drawn - 1)(rng));
		CAPTURE(slot);
		REQUIRE(state.apply(Make(0, sim::CommandType::AnnounceCard, slot)));

		CHECK(state.get_view(0).announced == before.hand[slot]);
		CHECK(state.get_view(1).opponent_announced == before.hand[slot]);

		for (uint16_t step = 0; step < sim::STEPS_PER_ROUND; ++step) state.update();
	}
}

TEST_CASE("wait_for_step returns only newer steps and skips to the latest")
{
	SimLoop loop(std::string(GENESIS_DATA_DIR) + "/cards.json");
	// Not started: nothing new is published, so waiting times out.
	const std::optional<SimLoop::Published> initial = loop.wait_for_step(0, std::chrono::milliseconds(0));
	REQUIRE(initial.has_value()); // the constructor published step 1
	CHECK_FALSE(loop.wait_for_step(initial->step, std::chrono::milliseconds(50)).has_value());

	loop.start();
	REQUIRE(loop.submit(Make(0, sim::CommandType::PickClass, static_cast<uint8_t>(sim::COLOR::RED))));
	const std::optional<SimLoop::Published> next = loop.wait_for_step(initial->step, std::chrono::seconds(1));
	REQUIRE(next.has_value());
	CHECK(next->step > initial->step);

	// A slow reader gets the newest views, not every step in between.
	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	const std::optional<SimLoop::Published> later = loop.wait_for_step(next->step, std::chrono::seconds(1));
	REQUIRE(later.has_value());
	CHECK(later->step >= next->step + 4);
	CHECK(later->views[0].has_class);
	loop.stop();
}
