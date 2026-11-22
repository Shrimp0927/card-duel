#include "command_buffer.hpp"

namespace sim
{
	CommandBuffer::CommandBuffer() : read_buffer(std::make_unique<std::queue<Command>>()), write_buffer(std::make_unique<std::queue<Command>>()) {};

	void CommandBuffer::swap_buffers()
	{
		using std::swap;
		std::lock_guard<std::mutex> lock(this->mutex);
		swap(this->read_buffer, this->write_buffer);
	};

	bool CommandBuffer::submit_command(Command &c)
	{
		std::lock_guard<std::mutex> lock(this->mutex);
		if (this->write_buffer->size() >= this->MAX_LEN_BUFFER) return false;
		this->write_buffer->push(std::move(c));
		return true;
	};
};
