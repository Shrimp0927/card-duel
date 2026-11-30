#pragma once
#include "game_session.hpp"

// Single player: the sim runs in this process on its own thread. The caller starts and stops it.
class LocalSession final : public GameSession
{
public:
	LocalSession(SimLoop &sim, uint8_t player) : sim(sim), seat(player) {}

	Status status() const override { return Status::PLAYING; }
	std::string message() const override { return {}; }
	uint8_t player() const override { return seat; }
	std::optional<sim::PlayerView> view() const override { return sim.view(seat); }
	const sim::CardTable &cards() const override { return sim.cards(); }
	void submit(sim::CommandType type, uint8_t arg) override { sim.submit({seat, type, arg}); }

private:
	SimLoop &sim;
	const uint8_t seat;
};
