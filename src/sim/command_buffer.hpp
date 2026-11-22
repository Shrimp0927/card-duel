#pragma once
#include <memory>
#include <mutex>
#include <queue>
#include <utility>
#include "command.hpp"

namespace sim
{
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
		bool submit_command(Command &c);
		template <class F>
		void drain(F&& apply)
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
