#include <cstddef>
#include <optional>
#include <catch2/catch_test_macros.hpp>
#include "net/codec.hpp"

TEST_CASE("handshake messages round trip")
{
	CHECK(net::decode_hello(net::encode_hello()) == net::PROTOCOL_VERSION);
	CHECK(net::decode_hello(net::encode_hello(99)) == 99u);
	CHECK(net::decode_welcome(net::encode_welcome(1)) == 1);
	CHECK(net::decode_reject(net::encode_reject(net::RejectReason::ServerFull)) == net::RejectReason::ServerFull);
}

TEST_CASE("decoders reject the wrong type, wrong size and out-of-range values")
{
	CHECK_FALSE(net::decode_hello(net::encode_welcome(0)).has_value());
	CHECK_FALSE(net::decode_hello(net::Message{net::MessageType::Hello, {std::byte{1}}}).has_value());
	CHECK_FALSE(net::decode_welcome(net::Message{net::MessageType::Welcome, {std::byte{2}}}).has_value());
	CHECK_FALSE(net::decode_reject(net::Message{net::MessageType::Reject, {std::byte{0}}}).has_value());
	CHECK_FALSE(net::decode_command(net::Message{net::MessageType::Command, {std::byte{9}, std::byte{0}}}).has_value());
	CHECK_FALSE(net::decode_command(net::Message{net::MessageType::Command, {std::byte{1}}}).has_value());

	net::Message snapshot = net::encode_snapshot(sim::PlayerView{});
	snapshot.payload.push_back(std::byte{0});
	CHECK_FALSE(net::decode_snapshot(snapshot).has_value());
	snapshot.payload.pop_back();
	snapshot.payload[0] = std::byte{7}; // phase out of range
	CHECK_FALSE(net::decode_snapshot(snapshot).has_value());
}

TEST_CASE("commands round trip without a player id")
{
	const std::optional<net::ClientCommand> command = net::decode_command(net::encode_command(sim::CommandType::SwapCard, 4));
	REQUIRE(command.has_value());
	CHECK(command->type == sim::CommandType::SwapCard);
	CHECK(command->arg == 4);
	CHECK(net::encode_command(sim::CommandType::SwapCard, 4).payload.size() == 2);
}

TEST_CASE("snapshots round trip a real game view")
{
	sim::SimState state(sim::CARDS, 5);
	REQUIRE(state.pick_class(0, sim::COLOR::BLACK));
	REQUIRE(state.pick_class(1, sim::COLOR::RED));
	REQUIRE(state.announce_card(0, 1));
	REQUIRE(state.select_card(0, 3));
	for (uint16_t step = 0; step < sim::STEPS_PER_ROUND + 10; ++step) state.update();

	for (uint8_t player = 0; player < sim::MAX_PLAYERS; ++player)
	{
		const sim::PlayerView view = state.get_view(player);
		const std::optional<sim::PlayerView> decoded = net::decode_snapshot(net::encode_snapshot(view));
		REQUIRE(decoded.has_value());

		CHECK(decoded->phase == view.phase);
		CHECK(decoded->round == view.round);
		CHECK(decoded->steps_left == view.steps_left);
		CHECK(decoded->winner == view.winner);
		CHECK(decoded->hand == view.hand);
		CHECK(decoded->selected == view.selected);
		CHECK(decoded->drawn == view.drawn);
		CHECK(decoded->announced == view.announced);
		CHECK(decoded->swapped == view.swapped);
		CHECK(decoded->has_class == view.has_class);
		CHECK(decoded->color == view.color);
		CHECK(decoded->hp == view.hp);
		CHECK(decoded->opponent_has_class == view.opponent_has_class);
		CHECK(decoded->opponent_color == view.opponent_color);
		CHECK(decoded->opponent_hp == view.opponent_hp);
		CHECK(decoded->opponent_announced == view.opponent_announced);
		CHECK(decoded->last_result.played == view.last_result.played);
		CHECK(decoded->last_result.damage == view.last_result.damage);
		CHECK(decoded->last_result.healed == view.last_result.healed);
		CHECK(decoded->last_result.hp == view.last_result.hp);
	}
}

TEST_CASE("ping has an empty payload")
{
	CHECK(net::is_ping(net::encode_ping()));
	CHECK_FALSE(net::is_ping(net::Message{net::MessageType::Ping, {std::byte{0}}}));
	CHECK_FALSE(net::is_ping(net::encode_welcome(0)));
}
