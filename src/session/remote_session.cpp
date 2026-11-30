#include "remote_session.hpp"

#include <sys/socket.h>
#include <unistd.h>
#include "../net/codec.hpp"
#include "../net/socket.hpp"

namespace
{
	std::string reject_text(net::RejectReason reason)
	{
		switch (reason)
		{
		case net::RejectReason::VersionMismatch: return "the server runs a different version of the game";
		case net::RejectReason::ServerFull: return "the server is full";
		case net::RejectReason::BadHello: return "the server didn't understand our hello";
		}
		return "the server refused the connection";
	}
}

RemoteSession::RemoteSession(std::string host, uint16_t port)
	: card_table(BuiltInCards()), host(std::move(host)), port(port)
{
	reader = std::jthread([this](std::stop_token stop) { read_loop(stop); });
	pinger = std::jthread([this](std::stop_token stop) { ping_loop(stop); });
}

RemoteSession::~RemoteSession()
{
	{
		std::lock_guard<std::mutex> lock(mutex);
		closing = true;
		// Unblocks the reader's recv(). A reader still connecting gives up on request_stop().
		if (fd >= 0) ::shutdown(fd, SHUT_RDWR);
	}
	reader.request_stop();
	pinger.request_stop(); // wakes its wait_for
	if (pinger.joinable()) pinger.join();
	if (reader.joinable()) reader.join();
	if (fd >= 0) ::close(fd);
}

GameSession::Status RemoteSession::status() const
{
	std::lock_guard<std::mutex> lock(mutex);
	return current_status;
}

std::string RemoteSession::message() const
{
	std::lock_guard<std::mutex> lock(mutex);
	return end_message;
}

uint8_t RemoteSession::player() const
{
	std::lock_guard<std::mutex> lock(mutex);
	return seat;
}

std::optional<sim::PlayerView> RemoteSession::view() const
{
	std::lock_guard<std::mutex> lock(mutex);
	return latest;
}

void RemoteSession::submit(sim::CommandType type, uint8_t arg)
{
	send(net::encode_command(type, arg));
}

bool RemoteSession::send(const net::Message &message)
{
	std::lock_guard<std::mutex> send_lock(send_mutex);
	int socket;
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (closing || current_status == Status::ENDED) return false;
		socket = fd;
	}
	return socket >= 0 && net::send_message(socket, message);
}

void RemoteSession::end(const std::string &why)
{
	std::lock_guard<std::mutex> lock(mutex);
	if (current_status == Status::ENDED) return;
	current_status = Status::ENDED;
	end_message = why;
}

void RemoteSession::read_loop(std::stop_token stop)
{
	const int connected = net::connect_to(host.c_str(), port, CONNECT_TIMEOUT, stop);
	if (connected < 0)
	{
		end("couldn't connect to " + host + ":" + std::to_string(port));
		return;
	}
	{
		std::lock_guard<std::mutex> lock(mutex);
		fd = connected;
		if (closing) return; // the destructor closes fd
	}
	if (!send(net::encode_hello()))
	{
		end("lost the connection while joining");
		return;
	}

	const std::optional<net::Message> reply = net::recv_message(connected);
	if (!reply)
	{
		end("the server closed the connection while joining");
		return;
	}
	if (const std::optional<net::RejectReason> reason = net::decode_reject(*reply))
	{
		end(reject_text(*reason));
		return;
	}
	const std::optional<uint8_t> welcomed = net::decode_welcome(*reply);
	if (!welcomed)
	{
		end("unexpected reply from the server");
		return;
	}
	{
		std::lock_guard<std::mutex> lock(mutex);
		seat = *welcomed;
		current_status = Status::WAITING;
	}

	while (const std::optional<net::Message> message = net::recv_message(connected))
	{
		const std::optional<sim::PlayerView> snapshot = net::decode_snapshot(*message);
		if (!snapshot) continue; // nothing else is expected after Welcome; ignore it

		std::lock_guard<std::mutex> lock(mutex);
		latest = *snapshot;
		current_status = Status::PLAYING;
	}

	bool game_over;
	{
		std::lock_guard<std::mutex> lock(mutex);
		game_over = latest && latest->phase == sim::PHASE::OVER;
	}
	// The server ends the match for everyone when a player leaves, so this can't tell an opponent
	// quitting from the server going down.
	end(game_over ? "game over" : "the other player left, or the server stopped");
}

void RemoteSession::ping_loop(std::stop_token stop)
{
	std::mutex wait_mutex;
	std::unique_lock<std::mutex> wait_lock(wait_mutex);
	// Ping every interval once connected. Hello counts as traffic too, so the first Ping can
	// come up to an interval after connecting.
	while (!stop.stop_requested())
	{
		bool connected;
		{
			std::lock_guard<std::mutex> lock(mutex);
			connected = fd >= 0;
		}
		if (connected) send(net::encode_ping());
		ping_wake.wait_for(wait_lock, stop, net::PING_INTERVAL, [] { return false; });
	}
}
