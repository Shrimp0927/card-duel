#pragma once
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include "game_session.hpp"
#include "../net/protocol.hpp"

// Multiplayer: the sim runs in genesis_server. This connects to it, keeps the latest Snapshot,
// and sends Commands and Pings.
//
// Threads:
//   reader  connects, does the Hello/Welcome handshake, then stores each Snapshot as it arrives
//   pinger  sends a Ping every net::PING_INTERVAL so the server knows this client is alive
// The UI thread reads view()/status() and calls submit(); none of them block on the network
// except submit(), which writes a few bytes into the socket buffer.
class RemoteSession final : public GameSession
{
public:
	// Starts connecting in the background; watch status().
	RemoteSession(std::string host, uint16_t port);
	// Closes the connection (the server then ends the match) and joins the threads.
	~RemoteSession() override;
	RemoteSession(const RemoteSession &) = delete;
	RemoteSession &operator=(const RemoteSession &) = delete;

	Status status() const override;
	std::string message() const override;
	uint8_t player() const override;
	std::optional<sim::PlayerView> view() const override;
	const sim::CardTable &cards() const override { return card_table; }
	void submit(sim::CommandType type, uint8_t arg) override;

private:
	// How long to try reaching the server before showing "couldn't connect".
	static constexpr std::chrono::seconds CONNECT_TIMEOUT{5};

	const sim::CardTable card_table;
	const std::string host;
	const uint16_t port;

	mutable std::mutex mutex;
	int fd = -1; // set by the reader once connected; closed by the destructor
	bool closing = false;
	Status current_status = Status::CONNECTING;
	std::string end_message;
	uint8_t seat = 0;
	std::optional<sim::PlayerView> latest;

	std::mutex send_mutex; // one writer at a time on fd (UI thread and pinger)
	std::condition_variable_any ping_wake; // the pinger sleeps on it; request_stop() wakes it

	std::jthread reader;
	std::jthread pinger;

	void read_loop(std::stop_token stop);
	void ping_loop(std::stop_token stop);
	bool send(const net::Message &message);
	void end(const std::string &why);
};
