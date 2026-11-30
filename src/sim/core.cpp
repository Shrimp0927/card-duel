#include "core.hpp"
#include "cards_json.hpp" // generated from data/cards.json, see CMakeLists.txt
#include <charconv>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace
{
	std::string ReadField(const std::string &object, const std::string &key)
	{
		const size_t key_start = object.find('"' + key + '"');
		if (key_start == std::string::npos) throw std::runtime_error("cards: missing field " + key);

		const size_t colon = object.find(':', key_start);
		const size_t value_start = object.find_first_not_of(" \t\r\n", colon + 1);
		if (colon == std::string::npos || value_start == std::string::npos) throw std::runtime_error("cards: missing value for " + key);

		if (object[value_start] == '"')
		{
			const size_t value_end = object.find('"', value_start + 1);
			if (value_end == std::string::npos) throw std::runtime_error("cards: unterminated value for " + key);
			return object.substr(value_start + 1, value_end - value_start - 1);
		};

		const size_t value_end = object.find_first_of(", \t\r\n", value_start);
		return object.substr(value_start, value_end - value_start);
	};

	uint8_t ReadNumber(const std::string &object, const std::string &key)
	{
		const std::string field = ReadField(object, key);
		uint8_t number = 0;
		const std::from_chars_result result = std::from_chars(field.data(), field.data() + field.size(), number);

		if (result.ec != std::errc() || result.ptr != field.data() + field.size())
		{
			throw std::runtime_error("cards: bad number for " + key + ": " + field);
		};

		return number;
	};

	sim::COLOR ReadColor(const std::string &object)
	{
		const std::string field = ReadField(object, "color");

		if (field == "red") return sim::COLOR::RED;
		if (field == "black") return sim::COLOR::BLACK;

		throw std::runtime_error("cards: unknown color " + field);
	};

	sim::EFFECT ReadEffect(const std::string &object)
	{
		const std::string field = ReadField(object, "effect");

		if (field == "attack") return sim::EFFECT::ATTACK;
		if (field == "pure_attack") return sim::EFFECT::PURE_ATTACK;
		if (field == "defend") return sim::EFFECT::DEFEND;
		if (field == "disable") return sim::EFFECT::DISABLE;
		if (field == "heal") return sim::EFFECT::HEAL;

		throw std::runtime_error("cards: unknown effect " + field);
	};
};

sim::CardTable ParseCards(std::string_view json, const std::string &source)
{
	const std::string text(json);
	sim::CardTable cards = {};
	size_t count = 0;
	size_t cursor = text.find('[');

	if (cursor == std::string::npos) throw std::runtime_error("cards: no card list in " + source);

	while ((cursor = text.find('{', cursor)) != std::string::npos)
	{
		const size_t end = text.find('}', cursor);
		if (end == std::string::npos) throw std::runtime_error("cards: unterminated card in " + source);
		if (count >= sim::MAX_CARDS) throw std::runtime_error("cards: more than 52 cards in " + source);

		const std::string object = text.substr(cursor, end - cursor);
		if (ReadNumber(object, "id") != count) throw std::runtime_error("cards: card ids must run from 0 in order in " + source);

		cards[count] = {ReadColor(object), ReadEffect(object), ReadNumber(object, "value")};
		++count;
		cursor = end;
	}

	if (count != sim::MAX_CARDS) throw std::runtime_error("cards: expected 52 cards in " + source);

	return cards;
}

sim::CardTable LoadCards(const std::string &path)
{
	std::ifstream file(path);
	if (!file) throw std::runtime_error("cards: cannot open " + path);

	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	return ParseCards(text, path);
}

const sim::CardTable &BuiltInCards()
{
	// Parsed on first use. The tests parse the same bytes, so a bad cards.json fails the build's
	// tests rather than a player's game.
	static const sim::CardTable cards = ParseCards(embedded::CARDS_JSON, "the built-in cards.json");
	return cards;
}

SimLoop::SimLoop(const sim::CardTable &cards) : card_table(cards), state(card_table)
{
	this->publish_views();
}

void SimLoop::start()
{
	if (this->thread.joinable()) return;
	// The sim thread isn't running, so this thread may touch the state and drain the queue.
	this->state = sim::SimState(this->card_table);
	this->commands.drain([](const sim::Command &) {});
	this->publish_views();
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

bool SimLoop::submit(const sim::Command &command)
{
	return this->commands.submit_command(command);
}

sim::PlayerView SimLoop::view(uint8_t player) const
{
	std::lock_guard<std::mutex> lock(this->view_mutex);
	return this->views[player];
}

const sim::CardTable &SimLoop::cards() const
{
	return this->card_table;
}

void SimLoop::step()
{
	this->commands.drain([this](const sim::Command &command) { this->state.apply(command); });
	this->state.update();
	this->publish_views();
}

void SimLoop::publish_views()
{
	Views next;
	for (uint8_t player = 0; player < sim::MAX_PLAYERS; ++player) next[player] = this->state.get_view(player);

	{
		std::lock_guard<std::mutex> lock(this->view_mutex);
		this->views = next;
		++this->published_step;
	}
	this->view_published.notify_all();
}

std::optional<SimLoop::Published> SimLoop::wait_for_step(uint64_t after, std::chrono::milliseconds timeout) const
{
	std::unique_lock<std::mutex> lock(this->view_mutex);
	if (!this->view_published.wait_for(lock, timeout, [&] { return this->published_step > after; })) return std::nullopt;
	return Published{this->published_step, this->views};
}
