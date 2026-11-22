#pragma once
#include <chrono>
#include <cstdint>
#include <stop_token>
#include <thread>
#include "sim_state.hpp"
#include "command_buffer.hpp"

class SimLoop
{
private:
	using Clock = std::chrono::steady_clock;

	static constexpr uint8_t ticks_per_second = 30;
	static constexpr uint8_t max_steps_per_tick = 8;
	static constexpr Clock::duration time_step =
		std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / ticks_per_second));

	sim::SimState state = sim::SimState();
	sim::CommandBuffer commands = sim::CommandBuffer();

	std::jthread thread;

	void run(std::stop_token stop_token);
	void step();

public:
	SimLoop() {};
	void start();
	void stop();
};
