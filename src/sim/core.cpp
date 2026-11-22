#include "core.hpp"

void SimLoop::start()
{
	if (this->thread.joinable()) return;
	this->thread = std::jthread([this](std::stop_token stop_token) { this->run(stop_token); });
}

void SimLoop::stop()
{
	if (!this->thread.joinable()) return;
	this->thread.request_stop();
	this->thread.join();
}

void SimLoop::run(std::stop_token stop_token)
{
	Clock::time_point next = Clock::now() + time_step;

	while (!stop_token.stop_requested())
	{
		const Clock::time_point now = Clock::now();
		uint8_t steps_this_tick = 0;

		while (next <= now && steps_this_tick < max_steps_per_tick)
		{
			this->step();
			next += time_step;
			++steps_this_tick;
		}

		if (next <= now) next = now + time_step;

		std::this_thread::sleep_until(next);
	}
}

void SimLoop::step()
{
	commands.drain([this](const sim::Command& c) { this->state.apply(c); });
	this->state.update();
}
