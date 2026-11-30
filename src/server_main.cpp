// Dedicated server: hosts one 2-player match, then exits.
//
// This file is the bridge between the network and the sim: Commands come in from the sockets
// and go to sim.submit(); views come out of the sim and go to the sockets as Snapshots.
//
// Threads:
//   main        waits for both seats, starts the sim, then hands each new step's Snapshots to
//               the writers until the match ends; then shuts down
//   accept      blocks in accept_client(); seats up to 2 connections, rejects the rest
//   connection  one per seat; reads Hello, sends Welcome, then feeds Commands to the sim.
//               Its recv times out after HEARTBEAT_TIMEOUT, so a client that stops sending
//               (not even a Ping) is treated as gone
//   writer      one per seat during the match; sends that player's latest Snapshot
//   sim         SimLoop's thread; only ticks the game and publishes views, never touches a socket
//   signal      waits for SIGINT/SIGTERM and asks the server to stop
//
// Each writer has a one-message outbox that main overwrites with the newest Snapshot. So no
// socket can block the sim or main, and a slow client only delays itself: it skips stale
// Snapshots and gets the newest one when it catches up, while the other player is unaffected.
//
// The server is authoritative: a client only sends (type, arg). The player id comes from the
// seat its connection holds, and the sim decides whether each command is legal.

#include <array>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <print>
#include <string>
#include <thread>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "net/codec.hpp"
#include "net/socket.hpp"
#include "sim/core.hpp"

namespace
{
	constexpr uint16_t DEFAULT_PORT = 7777;
	constexpr const char *DEFAULT_CARDS_PATH = "data/cards.json";
	// A client that stops reading would block its writer forever; fail the send (and end the
	// match) instead.
	constexpr int SEND_TIMEOUT_SECONDS = 2;
	// How long main waits for a new step before re-checking whether it should stop.
	constexpr std::chrono::milliseconds STEP_WAIT{100};

	class Server
	{
	private:
		// Latest-only mailbox between main and one writer: posting overwrites whatever the writer
		// hasn't sent yet, so it never grows.
		struct Outbox
		{
			std::mutex mutex;
			std::condition_variable ready;
			std::optional<net::Message> latest;
			bool closed = false; // no more posts; the writer sends what's left and exits
		};

		struct Seat
		{
			int fd = -1;           // guarded by Server::mutex
			bool welcomed = false; // guarded by Server::mutex
			std::mutex send_mutex; // one sender at a time on fd
			std::thread thread;    // the connection thread; touched only by the accept thread and shutdown
			Outbox outbox;
			std::thread writer;    // started by main when the match locks; joined in shutdown
		};

		const uint16_t port;
		SimLoop sim;
		int listen_fd = -1;
		std::thread accept_thread;

		std::mutex mutex;
		std::condition_variable changed;
		std::array<Seat, sim::MAX_PLAYERS> seats;
		bool match_locked = false; // both seats filled; no more seat changes
		bool game_started = false; // the sim is running; commands are forwarded
		bool stopping = false;
		std::string stop_reason;

		bool all_welcomed() const
		{
			for (const Seat &seat : seats)
				if (!seat.welcomed) return false;
			return true;
		}

		void request_stop_locked(const std::string &reason)
		{
			if (stopping) return;
			stopping = true;
			stop_reason = reason;
			changed.notify_all();
		}

		bool send_to(uint8_t player, const net::Message &message)
		{
			Seat &seat = seats[player];
			std::lock_guard<std::mutex> send_lock(seat.send_mutex);
			int fd;
			{
				std::lock_guard<std::mutex> lock(mutex);
				fd = seat.fd;
			}
			return fd >= 0 && net::send_message(fd, message);
		}

		// Main thread: give each player's writer their own view. Never blocks on a socket.
		void broadcast(const SimLoop::Views &views)
		{
			for (uint8_t player = 0; player < sim::MAX_PLAYERS; ++player)
			{
				net::Message snapshot = net::encode_snapshot(views[player]);
				Outbox &outbox = seats[player].outbox;
				{
					std::lock_guard<std::mutex> lock(outbox.mutex);
					if (outbox.closed) continue;
					outbox.latest = std::move(snapshot);
				}
				outbox.ready.notify_one();
			}
		}

		// Writer thread for one seat: send whatever is newest in the outbox until it is closed
		// and empty. A failed send ends the match.
		void writer_loop(uint8_t player)
		{
			Outbox &outbox = seats[player].outbox;
			while (true)
			{
				net::Message message;
				{
					std::unique_lock<std::mutex> lock(outbox.mutex);
					outbox.ready.wait(lock, [&] { return outbox.latest.has_value() || outbox.closed; });
					if (!outbox.latest) return; // closed and nothing left to send
					message = std::move(*outbox.latest);
					outbox.latest.reset();
				}

				if (send_to(player, message)) continue;

				std::lock_guard<std::mutex> lock(mutex);
				request_stop_locked("lost connection to player " + std::to_string(player));
				return;
			}
		}

		void close_outboxes()
		{
			for (Seat &seat : seats)
			{
				{
					std::lock_guard<std::mutex> lock(seat.outbox.mutex);
					seat.outbox.closed = true;
				}
				seat.outbox.ready.notify_one();
			}
		}

		void accept_loop()
		{
			while (true)
			{
				const int fd = net::accept_client(listen_fd);
				if (fd < 0)
				{
					std::lock_guard<std::mutex> lock(mutex);
					if (stopping) return;
					std::println(stderr, "accept failed, retrying");
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
					continue;
				}

				const timeval send_timeout = {SEND_TIMEOUT_SECONDS, 0};
				::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &send_timeout, sizeof(send_timeout));
				const timeval recv_timeout = {static_cast<time_t>(net::HEARTBEAT_TIMEOUT.count()), 0};
				::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &recv_timeout, sizeof(recv_timeout));

				std::thread finished;
				std::optional<uint8_t> seated;
				{
					std::lock_guard<std::mutex> lock(mutex);
					if (stopping)
					{
						::close(fd);
						return;
					}

					for (uint8_t player = 0; player < sim::MAX_PLAYERS && !match_locked && !seated; ++player)
					{
						Seat &seat = seats[player];
						if (seat.fd >= 0) continue;
						// A previous client left this seat; its thread has released it and is exiting.
						finished = std::move(seat.thread);
						seat.fd = fd;
						seat.welcomed = false;
						seat.thread = std::thread(&Server::connection_loop, this, player, fd);
						seated = player;
					}
				}

				if (finished.joinable()) finished.join();

				if (seated)
				{
					std::println("connection accepted into seat {}", *seated);
					continue;
				}

				std::println("connection rejected: server full");
				net::send_message(fd, net::encode_reject(net::RejectReason::ServerFull));
				::close(fd);
			}
		}

		// recv_message failed: was it the heartbeat timeout? errno is still recv()'s.
		static const char *recv_failure()
		{
			return (errno == EAGAIN || errno == EWOULDBLOCK) ? "timed out (no ping)" : "disconnected";
		}

		void connection_loop(uint8_t player, int fd)
		{
			const std::optional<net::Message> hello = net::recv_message(fd);
			const char *failure = hello ? "" : recv_failure();
			const std::optional<uint32_t> version = hello ? net::decode_hello(*hello) : std::nullopt;

			if (!version || *version != net::PROTOCOL_VERSION)
			{
				if (hello)
				{
					const net::RejectReason reason = version ? net::RejectReason::VersionMismatch : net::RejectReason::BadHello;
					send_to(player, net::encode_reject(reason));
				}
				std::println("seat {}: handshake failed{}{}", player, hello ? "" : ", ", failure);
				leave(player, fd, "handshake failed");
				return;
			}

			if (!send_to(player, net::encode_welcome(player)))
			{
				leave(player, fd, "disconnected");
				return;
			}

			{
				std::lock_guard<std::mutex> lock(mutex);
				seats[player].welcomed = true;
				changed.notify_all();
			}
			std::println("player {} joined", player);

			while (true)
			{
				const std::optional<net::Message> message = net::recv_message(fd);
				if (!message)
				{
					leave(player, fd, recv_failure());
					return;
				}
				if (net::is_ping(*message)) continue; // receiving it already reset the timeout

				const std::optional<net::ClientCommand> command = net::decode_command(*message);
				if (!command)
				{
					std::println("player {}: ignoring unexpected or malformed message (type {})", player, static_cast<int>(message->type));
					continue;
				}

				bool started;
				{
					std::lock_guard<std::mutex> lock(mutex);
					started = game_started;
				}
				if (!started) continue;

				if (!sim.submit({player, command->type, command->arg}))
					std::println("player {}: command queue full, dropped", player);
			}
		}

		// Connection thread, when its client is gone. Before the match is locked the seat is
		// freed for someone else; after, losing a player ends the match.
		void leave(uint8_t player, int fd, const std::string &why)
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (stopping) return; // shutdown() closes the fd after joining this thread

			if (match_locked)
			{
				request_stop_locked("player " + std::to_string(player) + " " + why);
				return;
			}

			::close(fd);
			seats[player].fd = -1;
			seats[player].welcomed = false;
			std::println("seat {} is free again ({})", player, why);
		}

		void shutdown()
		{
			{
				std::lock_guard<std::mutex> lock(mutex);
				stopping = true;
			}

			// Stop the game, then let each writer send its last Snapshot (e.g. the game-over one)
			// and exit. A writer stuck on a stalled client gives up after SEND_TIMEOUT_SECONDS.
			sim.stop();
			close_outboxes();
			for (Seat &seat : seats)
				if (seat.writer.joinable()) seat.writer.join();

			// Unblock accept() and every recv(), then wait for those threads.
			::shutdown(listen_fd, SHUT_RDWR);
			if (accept_thread.joinable()) accept_thread.join();
			::close(listen_fd);

			{
				std::lock_guard<std::mutex> lock(mutex);
				for (Seat &seat : seats)
					if (seat.fd >= 0) ::shutdown(seat.fd, SHUT_RDWR);
			}
			for (Seat &seat : seats)
			{
				if (seat.thread.joinable()) seat.thread.join();
				if (seat.fd >= 0) ::close(seat.fd);
				seat.fd = -1;
			}
		}

		// Main thread, during the match: wait for each new step, send it, stop at game over.
		void send_steps()
		{
			uint64_t sent_step = 0;
			while (true)
			{
				{
					std::lock_guard<std::mutex> lock(mutex);
					if (stopping) return;
				}

				const std::optional<SimLoop::Published> published = sim.wait_for_step(sent_step, STEP_WAIT);
				if (!published) continue;
				sent_step = published->step;
				broadcast(published->views);

				// The final Snapshot (phase OVER) is in both outboxes; shutdown flushes them.
				const sim::PlayerView &view = published->views[0];
				if (view.phase == sim::PHASE::OVER)
				{
					std::lock_guard<std::mutex> lock(mutex);
					request_stop_locked("game over, player " + std::to_string(view.winner) + " wins");
				}
			}
		}

	public:
		Server(uint16_t port, const std::string &cards_path) : port(port), sim(cards_path) {}

		void stop(const std::string &reason)
		{
			std::lock_guard<std::mutex> lock(mutex);
			request_stop_locked(reason);
		}

		int run()
		{
			listen_fd = net::listen_on(port);
			if (listen_fd < 0)
			{
				std::println(stderr, "could not listen on port {}", port);
				return EXIT_FAILURE;
			}
			std::println("listening on port {}, waiting for {} players", port, sim::MAX_PLAYERS);

			accept_thread = std::thread(&Server::accept_loop, this);

			bool start_game;
			{
				std::unique_lock<std::mutex> lock(mutex);
				changed.wait(lock, [this] { return stopping || all_welcomed(); });
				start_game = !stopping;
				match_locked = start_game;
			}

			if (start_game)
			{
				std::println("both players joined, starting the match");
				// Seats can't change any more, so each writer's fd stays valid until shutdown.
				for (uint8_t player = 0; player < sim::MAX_PLAYERS; ++player)
					seats[player].writer = std::thread(&Server::writer_loop, this, player);
				sim.start();
				{
					std::lock_guard<std::mutex> lock(mutex);
					game_started = true;
				}
				send_steps();
			}

			std::string reason;
			{
				std::lock_guard<std::mutex> lock(mutex);
				reason = stop_reason;
			}
			std::println("stopping: {}", reason);
			shutdown();
			return EXIT_SUCCESS;
		}
	};

	std::optional<uint16_t> ParsePort(const char *text)
	{
		char *end = nullptr;
		const long value = std::strtol(text, &end, 10);
		if (end == text || *end != '\0' || value <= 0 || value > UINT16_MAX) return std::nullopt;
		return static_cast<uint16_t>(value);
	}
}

int main(int argc, char **argv)
{
	if (argc > 3)
	{
		std::println(stderr, "usage: {} [port] [cards.json]", argv[0]);
		return EXIT_FAILURE;
	}

	const std::optional<uint16_t> port = argc > 1 ? ParsePort(argv[1]) : DEFAULT_PORT;
	if (!port)
	{
		std::println(stderr, "invalid port: {}", argv[1]);
		return EXIT_FAILURE;
	}
	const std::string cards_path = argc > 2 ? argv[2] : DEFAULT_CARDS_PATH;

	// Handle SIGINT/SIGTERM on a dedicated thread with sigwait(): block them here so every
	// thread started after this inherits the mask. SIGUSR1 wakes that thread at normal exit.
	sigset_t signals;
	sigemptyset(&signals);
	sigaddset(&signals, SIGINT);
	sigaddset(&signals, SIGTERM);
	sigaddset(&signals, SIGUSR1);
	pthread_sigmask(SIG_BLOCK, &signals, nullptr);

	std::optional<Server> server;
	try
	{
		server.emplace(*port, cards_path);
	}
	catch (const std::exception &error)
	{
		std::println(stderr, "failed to start: {}", error.what());
		return EXIT_FAILURE;
	}

	std::thread signal_thread([&] {
		int signal = 0;
		sigwait(&signals, &signal);
		if (signal != SIGUSR1) server->stop(signal == SIGINT ? "interrupted" : "terminated");
	});

	const int status = server->run();

	pthread_kill(signal_thread.native_handle(), SIGUSR1);
	signal_thread.join();
	return status;
}
