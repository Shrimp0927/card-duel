#pragma once
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <stop_token>
#include <string>
#include <string_view>
#include <mutex>
#include <optional>
#include <thread>
#include "command_buffer.hpp"
#include "sim_state.hpp"

// The cards from data/cards.json as it was at build time; it's compiled into the program, so
// nothing is read from disk. Parsed once, on first use.
const sim::CardTable &BuiltInCards();
// Parse a cards.json document. `source` names it in error messages. Throws std::runtime_error
// if it isn't exactly 52 well-formed cards with ids 0..51 in order.
sim::CardTable ParseCards(std::string_view json, const std::string &source);
// Read and parse a cards.json file (tests, tools). The game itself uses BuiltInCards().
sim::CardTable LoadCards(const std::string &path);

class SimLoop
{
public:
	using Views = std::array<sim::PlayerView, sim::MAX_PLAYERS>;

	// Both players' views as of one step. `step` counts every step ever published, so a
	// reader can tell whether it has seen these views already.
	struct Published
	{
		uint64_t step;
		Views views;
	};

private:
	using Clock = std::chrono::steady_clock;

	static constexpr uint8_t ticks_per_second = 30;
	static constexpr uint8_t max_steps_per_tick = 8;
	static constexpr Clock::duration time_step =
		std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / ticks_per_second));

	const sim::CardTable card_table;
	sim::SimState state;
	sim::CommandBuffer commands;

	// Copies of each player's view, refreshed after every step so other threads can read
	// them without touching `state`. Waiters are woken on each publish.
	mutable std::mutex view_mutex;
	mutable std::condition_variable view_published;
	Views views = {};
	uint64_t published_step = 0;

	std::jthread thread;

	void run(std::stop_token stop_token);
	void step();
	void publish_views();

public:
	explicit SimLoop(const sim::CardTable &cards = BuiltInCards());
	// Starts a fresh game on the sim thread, dropping any queued commands.
	void start();
	void stop();
	// Thread-safe. Queued until the next sim step. False if the queue is full.
	bool submit(const sim::Command &command);
	// Thread-safe. The view as of the last finished step.
	sim::PlayerView view(uint8_t player) const;
	// Fixed after construction, so safe to read from any thread.
	const sim::CardTable &cards() const;
	// Thread-safe. Blocks until views newer than step `after` are published, then returns the
	// latest (intermediate steps are skipped if the caller is slow). nullopt on timeout.
	std::optional<Published> wait_for_step(uint64_t after, std::chrono::milliseconds timeout) const;
};
