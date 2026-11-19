#include "sim_state.hpp"

void sim::SimState::tick()
{
	if (++this->step >= this->steps_per_round)
	{
		++this->round;
		this->step = 0;
	};
};

void sim::SimState::update()
{
	this->tick();
};
