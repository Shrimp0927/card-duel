#include "server_process.hpp"

#include <csignal>
#include <filesystem>
#include <string>
#include <thread>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
	// genesis_server is built into the same directory as the client.
	std::filesystem::path server_executable()
	{
		std::error_code error;
		const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", error);
		if (error) return "genesis_server";
		return self.parent_path() / "genesis_server";
	}
}

ServerProcess::~ServerProcess()
{
	stop();
}

bool ServerProcess::start(uint16_t port, const std::string &cards_path)
{
	if (poll() == Status::RUNNING) return true;

	const std::filesystem::path executable = server_executable();
	if (::access(executable.c_str(), X_OK) != 0)
	{
		last_error = "can't find " + executable.string();
		return false;
	}

	// Build everything the child needs before fork(): between fork and exec the child may only
	// make async-signal-safe calls, since other threads (raylib's, the sim's) held locks that
	// will never be released in the copy.
	const std::string executable_arg = executable.string();
	const std::string port_arg = std::to_string(port);
	char *const argv[] = {
		const_cast<char *>(executable_arg.c_str()),
		const_cast<char *>(port_arg.c_str()),
		const_cast<char *>(cards_path.c_str()),
		nullptr,
	};
	const pid_t parent = ::getpid();

	const pid_t pid = ::fork();
	if (pid < 0)
	{
		last_error = "fork failed";
		return false;
	}

	if (pid == 0)
	{
		// Die with the client, so a crashed client never leaves an orphan server holding the port.
		::prctl(PR_SET_PDEATHSIG, SIGTERM);
		if (::getppid() != parent) ::_exit(1); // the client already died before prctl
		::execv(argv[0], argv);
		::_exit(127); // exec failed
	}

	child = pid;
	server_port = port;
	status = Status::RUNNING;
	last_error.clear();
	return true;
}

void ServerProcess::stop(std::chrono::milliseconds grace)
{
	if (poll() != Status::RUNNING) return;

	::kill(child, SIGTERM);
	const auto deadline = std::chrono::steady_clock::now() + grace;
	int wait_status = 0;
	while (::waitpid(child, &wait_status, WNOHANG) == 0)
	{
		if (std::chrono::steady_clock::now() >= deadline)
		{
			::kill(child, SIGKILL);
			::waitpid(child, &wait_status, 0);
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}

	child = -1;
	status = Status::NOT_STARTED;
	last_error.clear();
}

ServerProcess::Status ServerProcess::poll()
{
	if (status != Status::RUNNING) return status;

	int wait_status = 0;
	const pid_t result = ::waitpid(child, &wait_status, WNOHANG);
	if (result == 0) return status; // still running
	if (result == child) record_exit(wait_status);
	else
	{
		// Shouldn't happen (someone else reaped it); treat it as gone.
		last_error = "lost track of the server";
		status = Status::EXITED;
		child = -1;
	}
	return status;
}

void ServerProcess::record_exit(int wait_status)
{
	if (WIFEXITED(wait_status))
	{
		const int code = WEXITSTATUS(wait_status);
		if (code == 0) last_error = "server finished";
		else if (code == 127) last_error = "couldn't run the server";
		else last_error = "server exited with code " + std::to_string(code) + " (port in use?)";
	}
	else if (WIFSIGNALED(wait_status))
	{
		last_error = "server killed by signal " + std::to_string(WTERMSIG(wait_status));
	}
	status = Status::EXITED;
	child = -1;
}
