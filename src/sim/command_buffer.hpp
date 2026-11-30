#pragma once
#include <cstddef>
#include <memory>
#include <mutex>
#include <queue>
#include "command.hpp"

namespace sim
{
	// Many producers (UI thread, network threads) submit commands; the sim thread drains them
	// once per step. Two queues: submit pushes to the write queue under the lock, drain swaps
	// the queues under the lock and then applies the read queue without holding it.
	class CommandBuffer
	{
	private:
		static constexpr size_t MAX_LEN_BUFFER = 64;
		std::mutex mutex;
		std::unique_ptr<std::queue<Command>> read_buffer;
		std::unique_ptr<std::queue<Command>> write_buffer;
		void swap_buffers();

	public:
		CommandBuffer();
		// False if the buffer is full; the command is dropped.
		bool submit_command(const Command &c);
		// Sim thread only.
		template <class F>
		void drain(F &&apply)
		{
			swap_buffers();
			while (!read_buffer->empty())
			{
				apply(read_buffer->front());
				read_buffer->pop();
			};
		};
	};
};
