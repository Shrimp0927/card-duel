#include "sim_state.hpp"
#include <algorithm>
#include <numeric>
#include <utility>

sim::SimState::SimState(const CardTable &card_table) : SimState(card_table, std::random_device{}()) {};

sim::SimState::SimState(const CardTable &card_table, uint32_t seed) : card_table(card_table), rng(seed) {};

uint8_t sim::SimState::random_index(uint8_t low, uint8_t high)
{
	return static_cast<uint8_t>(std::uniform_int_distribution<uint16_t>(low, high)(this->rng));
};

bool sim::SimState::can_move(uint8_t player) const
{
	return this->phase == PHASE::ROUND && player < MAX_PLAYERS;
};

void sim::SimState::tick()
{
	++this->step;

	if (this->step == ANNOUNCE_STEPS)
	{
		for (Player &player : this->players) this->fill_announce(player);
	};

	if (this->step >= STEPS_PER_ROUND)
	{
		this->end_round();
	};
};

void sim::SimState::deal()
{
	for (Player &player : this->players)
	{
		std::iota(player.cards.begin(), player.cards.end(), static_cast<uint8_t>(0));
		std::shuffle(player.cards.begin(), player.cards.end(), this->rng);
		player.hp = MAX_HP;
		player.selected = 0;
		player.drawn = HAND_SIZE;
		player.announced = NO_CARD;
		player.swapped = false;
	}

	this->last_result = RoundResult();
	this->winner = NO_PLAYER;
	this->round = 1;
	this->step = 0;
	this->phase = PHASE::ROUND;
};

void sim::SimState::fill_announce(Player &player)
{
	if (player.announced != NO_CARD) return;

	player.announced = player.cards[this->random_index(0, player.drawn - 1)];
};

void sim::SimState::fill_moves(Player &player)
{
	while (player.selected < PLAY_SIZE)
	{
		const uint8_t hand_index = this->random_index(player.selected, HAND_SIZE - 1);
		std::swap(player.cards[player.selected], player.cards[hand_index]);
		++player.selected;
	}
};

void sim::SimState::resolve()
{
	PlayedCards played = {};

	for (uint8_t player = 0; player < MAX_PLAYERS; ++player)
	{
		std::copy_n(this->players[player].cards.begin(), PLAY_SIZE, played[player].begin());
	}

	const Classes classes = {this->players[0].color, this->players[1].color};
	const Health hp = {this->players[0].hp, this->players[1].hp};

	this->last_result = ResolveRound(this->card_table, played, classes, hp, this->round);
	this->players[0].hp = this->last_result.hp[0];
	this->players[1].hp = this->last_result.hp[1];
};

void sim::SimState::check()
{
	const OUTCOME outcome = CheckRound({this->players[0].hp, this->players[1].hp});

	if (outcome == OUTCOME::CONTINUE) return;

	if (outcome == OUTCOME::SUDDEN_DEATH)
	{
		this->players[0].hp = SUDDEN_DEATH_HP;
		this->players[1].hp = SUDDEN_DEATH_HP;
		return;
	};

	this->winner = outcome == OUTCOME::FIRST_WINS ? 0 : 1;
	this->phase = PHASE::OVER;
};

void sim::SimState::refill(Player &player)
{
	const uint8_t pool_size = MAX_CARDS - HAND_SIZE + PLAY_SIZE;

	for (uint8_t slot = 0; slot < PLAY_SIZE; ++slot)
	{
		const uint8_t pool_index = this->random_index(slot, pool_size - 1);
		const uint8_t card_index = pool_index < PLAY_SIZE ? pool_index : pool_index + HAND_SIZE - PLAY_SIZE;
		std::swap(player.cards[slot], player.cards[card_index]);
	}

	player.selected = 0;
	player.drawn = PLAY_SIZE;
	player.announced = NO_CARD;
	player.swapped = false;
};

void sim::SimState::end_round()
{
	for (Player &player : this->players) this->fill_moves(player);

	this->resolve();
	this->check();
	this->step = 0;

	if (this->phase == PHASE::OVER) return;

	for (Player &player : this->players) this->refill(player);
	++this->round;
	this->phase = PHASE::BREAK;
};

bool sim::SimState::pick_class(uint8_t player, COLOR color)
{
	if (this->phase != PHASE::CLASS || player >= MAX_PLAYERS) return false;
	if (this->players[player].has_class) return false;

	this->players[player].color = color;
	this->players[player].has_class = true;

	if (this->players[0].has_class && this->players[1].has_class)
	{
		this->deal();
	};

	return true;
};

bool sim::SimState::announce_card(uint8_t player, uint8_t hand_index)
{
	if (!this->can_move(player)) return false;

	Player &target = this->players[player];
	if (target.announced != NO_CARD || hand_index >= target.drawn) return false;

	target.announced = target.cards[hand_index];
	return true;
};

bool sim::SimState::swap_card(uint8_t player, uint8_t hand_index)
{
	if (!this->can_move(player)) return false;

	Player &target = this->players[player];
	if (target.announced == NO_CARD || target.swapped) return false;
	if (hand_index < target.selected || hand_index >= HAND_SIZE) return false;
	if (target.cards[hand_index] == target.announced) return false;

	const uint8_t deck_index = this->random_index(HAND_SIZE, MAX_CARDS - 1);
	std::swap(target.cards[hand_index], target.cards[deck_index]);
	target.swapped = true;
	return true;
};

bool sim::SimState::select_card(uint8_t player, uint8_t hand_index)
{
	if (!this->can_move(player)) return false;

	Player &target = this->players[player];
	if (target.announced == NO_CARD || target.selected >= PLAY_SIZE) return false;
	if (hand_index < target.selected || hand_index >= HAND_SIZE) return false;

	std::swap(target.cards[target.selected], target.cards[hand_index]);
	++target.selected;
	return true;
};

bool sim::SimState::clear_selection(uint8_t player)
{
	if (!this->can_move(player)) return false;

	this->players[player].selected = 0;
	return true;
};

bool sim::SimState::apply(const Command &command)
{
	switch (command.type)
	{
	case CommandType::PickClass:
		if (command.arg > static_cast<uint8_t>(COLOR::BLACK)) return false;
		return this->pick_class(command.player_id, static_cast<COLOR>(command.arg));
	case CommandType::AnnounceCard:
		return this->announce_card(command.player_id, command.arg);
	case CommandType::SwapCard:
		return this->swap_card(command.player_id, command.arg);
	case CommandType::SelectCard:
		return this->select_card(command.player_id, command.arg);
	case CommandType::ClearSelection:
		return this->clear_selection(command.player_id);
	};

	return false;
};

sim::PlayerView sim::SimState::get_view(uint8_t player) const
{
	const Player &self = this->players[player];
	const Player &opponent = this->players[MAX_PLAYERS - 1 - player];
	PlayerView view = {};

	view.phase = this->phase;
	view.round = this->round;
	view.steps_left = (this->phase == PHASE::BREAK ? BREAK_STEPS : STEPS_PER_ROUND) - this->step;
	view.winner = this->winner;
	std::copy_n(self.cards.begin(), HAND_SIZE, view.hand.begin());
	view.selected = self.selected;
	view.drawn = self.drawn;
	view.announced = self.announced;
	view.swapped = self.swapped;
	view.has_class = self.has_class;
	view.color = self.color;
	view.hp = self.hp;
	view.opponent_has_class = opponent.has_class;
	view.opponent_color = opponent.color;
	view.opponent_hp = opponent.hp;
	view.opponent_announced = opponent.announced;
	view.last_result = this->last_result;

	return view;
};

const sim::Player &sim::SimState::get_player(uint8_t player) const
{
	return this->players[player];
};

void sim::SimState::update()
{
	if (this->phase == PHASE::BREAK)
	{
		if (++this->step >= BREAK_STEPS)
		{
			this->step = 0;
			this->phase = PHASE::ROUND;
		}
		return;
	}

	if (this->phase != PHASE::ROUND) return;

	this->tick();
};
