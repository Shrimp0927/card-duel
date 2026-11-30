#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <sys/types.h>

// A genesis_server child process that this client starts and owns ("host a game").
//
// The server is a separate program, not a thread: it is the same binary as the dedicated
// server, so hosting and dedicated servers behave identically, and a crash in one doesn't take
// down the other. The client then connects to it on localhost like any other player.
//
// Linux only: the child is started with PR_SET_PDEATHSIG, so it is killed if this client dies
// without calling stop() (crash, kill -9). That signal fires when the *thread* that started the
// child exits, so call start() from the main thread.
class ServerProcess
{
public:
	enum class Status : uint8_t
	{
		NOT_STARTED, // never started, or stopped by us
		RUNNING,
		EXITED,      // it ended on its own: match over, or it failed to start (e.g. port in use)
	};

	ServerProcess() = default;
	~ServerProcess();
	ServerProcess(const ServerProcess &) = delete;
	ServerProcess &operator=(const ServerProcess &) = delete;

	// Start genesis_server (found next to this executable) on `port`. False with error() set if
	// it couldn't be started; a server already running is left alone and counts as success.
	bool start(uint16_t port, const std::string &cards_path = "data/cards.json");

	// Ask the server to shut down (SIGTERM) and wait for it; kill it if it hasn't exited after
	// `grace`. Does nothing if it isn't running.
	void stop(std::chrono::milliseconds grace = std::chrono::milliseconds(3000));

	// Non-blocking: notices if the server has exited since the last call. Call it every frame.
	Status poll();

	uint16_t port() const { return server_port; }
	pid_t pid() const { return child; }
	// Why the last start failed, or how the server exited.
	const std::string &error() const { return last_error; }

private:
	pid_t child = -1;
	uint16_t server_port = 0;
	Status status = Status::NOT_STARTED;
	std::string last_error;

	void record_exit(int wait_status);
};
