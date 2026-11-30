#include "command_buffer.hpp"
#include <utility>

namespace sim
{
	CommandBuffer::CommandBuffer() : read_buffer(std::make_unique<std::queue<Command>>()), write_buffer(std::make_unique<std::queue<Command>>()) {};

	void CommandBuffer::swap_buffers()
	{
		std::lock_guard<std::mutex> lock(this->mutex);
		std::swap(this->read_buffer, this->write_buffer);
	};

	bool CommandBuffer::submit_command(const Command &c)
	{
		std::lock_guard<std::mutex> lock(this->mutex);
		if (this->write_buffer->size() >= MAX_LEN_BUFFER) return false;
		this->write_buffer->push(c);
		return true;
	};
};
