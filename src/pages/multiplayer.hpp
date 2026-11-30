#pragma once
#include <cstdint>
#include <string>
#include "common.hpp"

namespace Pages
{
	enum class MultiPlayerResult : uint8_t
	{
		NONE,
		BACK,
		HOST,      // start a server on this machine
		STOP_HOST, // shut down the server this client started
	};

	// What the page shows about the server this client hosts. Flow owns the process; the page
	// only draws its state and reports clicks.
	struct HostStatus
	{
		bool running = false;
		uint16_t port = 0;
		std::string message; // why it stopped or failed to start; empty if nothing to report
	};

	MultiPlayerResult DrawMultiPlayerScreen(const HostStatus &host);
};
