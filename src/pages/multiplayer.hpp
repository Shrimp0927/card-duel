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
		LAUNCH,    // join the hosted server and go to the game
		JOIN,      // join the server at MultiPlayerComponents::address
	};

	// What the page shows about the server this client hosts. Flow owns the process; the page
	// only draws its state and reports clicks.
	struct HostStatus
	{
		bool running = false;
		uint16_t port = 0;
		std::string message; // why it stopped or failed to start; empty if nothing to report
	};

	// The join box. Kept by Flow so the address survives leaving the page and coming back.
	struct MultiPlayerComponents
	{
		std::string address; // as typed; Flow parses it on JOIN
		bool editing = false; // the box has keyboard focus
		std::string join_error; // set by Flow when the address can't be used; cleared on edit
	};

	MultiPlayerResult DrawMultiPlayerScreen(MultiPlayerComponents &components, const HostStatus &host);
};
