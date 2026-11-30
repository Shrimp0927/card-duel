#include "codec.hpp"
#include <cstddef>
#include <vector>

namespace net
{
	namespace
	{
		class Writer
		{
		public:
			std::vector<std::byte> bytes;

			void u8(uint8_t value) { bytes.push_back(static_cast<std::byte>(value)); }
			void i8(int8_t value) { u8(static_cast<uint8_t>(value)); }
			void boolean(bool value) { u8(value ? 1 : 0); }
			void u16(uint16_t value)
			{
				u8(static_cast<uint8_t>(value & 0xFF));
				u8(static_cast<uint8_t>(value >> 8));
			}
			void u32(uint32_t value)
			{
				for (int shift = 0; shift < 32; shift += 8) u8(static_cast<uint8_t>((value >> shift) & 0xFF));
			}
		};

		// Reads fields in order. Any read past the end, or an out-of-range value, marks the
		// reader failed; check ok() once at the end.
		class Reader
		{
		private:
			const std::vector<std::byte> &bytes;
			std::size_t cursor = 0;
			bool failed = false;

		public:
			explicit Reader(const std::vector<std::byte> &bytes) : bytes(bytes) {}

			uint8_t u8()
			{
				if (cursor >= bytes.size())
				{
					failed = true;
					return 0;
				}
				return std::to_integer<uint8_t>(bytes[cursor++]);
			}
			int8_t i8() { return static_cast<int8_t>(u8()); }
			bool boolean()
			{
				const uint8_t value = u8();
				if (value > 1) failed = true;
				return value == 1;
			}
			uint16_t u16()
			{
				const uint16_t low = u8();
				return static_cast<uint16_t>(low | (static_cast<uint16_t>(u8()) << 8));
			}
			uint32_t u32()
			{
				uint32_t value = 0;
				for (int shift = 0; shift < 32; shift += 8) value |= static_cast<uint32_t>(u8()) << shift;
				return value;
			}
			// A u8 that must be at most `max`.
			uint8_t bounded(uint8_t max)
			{
				const uint8_t value = u8();
				if (value > max) failed = true;
				return value;
			}
			// Succeeded and consumed exactly the whole payload.
			bool ok() const { return !failed && cursor == bytes.size(); }
		};

		Message make(MessageType type, Writer &writer)
		{
			return Message{type, std::move(writer.bytes)};
		}
	}

	Message encode_hello(uint32_t version)
	{
		Writer writer;
		writer.u32(version);
		return make(MessageType::Hello, writer);
	}

	std::optional<uint32_t> decode_hello(const Message &message)
	{
		if (message.type != MessageType::Hello) return std::nullopt;
		Reader reader(message.payload);
		const uint32_t version = reader.u32();
		if (!reader.ok()) return std::nullopt;
		return version;
	}

	Message encode_welcome(uint8_t player_id)
	{
		Writer writer;
		writer.u8(player_id);
		return make(MessageType::Welcome, writer);
	}

	std::optional<uint8_t> decode_welcome(const Message &message)
	{
		if (message.type != MessageType::Welcome) return std::nullopt;
		Reader reader(message.payload);
		const uint8_t player_id = reader.bounded(sim::MAX_PLAYERS - 1);
		if (!reader.ok()) return std::nullopt;
		return player_id;
	}

	Message encode_reject(RejectReason reason)
	{
		Writer writer;
		writer.u8(static_cast<uint8_t>(reason));
		return make(MessageType::Reject, writer);
	}

	std::optional<RejectReason> decode_reject(const Message &message)
	{
		if (message.type != MessageType::Reject) return std::nullopt;
		Reader reader(message.payload);
		const uint8_t reason = reader.u8();
		if (!reader.ok()) return std::nullopt;
		if (reason < static_cast<uint8_t>(RejectReason::VersionMismatch) || reason > static_cast<uint8_t>(RejectReason::BadHello))
			return std::nullopt;
		return static_cast<RejectReason>(reason);
	}

	Message encode_ping()
	{
		return Message{MessageType::Ping, {}};
	}

	bool is_ping(const Message &message)
	{
		return message.type == MessageType::Ping && message.payload.empty();
	}

	Message encode_command(sim::CommandType type, uint8_t arg)
	{
		Writer writer;
		writer.u8(static_cast<uint8_t>(type));
		writer.u8(arg);
		return make(MessageType::Command, writer);
	}

	std::optional<ClientCommand> decode_command(const Message &message)
	{
		if (message.type != MessageType::Command) return std::nullopt;
		Reader reader(message.payload);
		const uint8_t type = reader.u8();
		const uint8_t arg = reader.u8();
		if (!reader.ok()) return std::nullopt;
		if (type < static_cast<uint8_t>(sim::CommandType::PickClass) || type > static_cast<uint8_t>(sim::CommandType::ClearSelection))
			return std::nullopt;
		return ClientCommand{static_cast<sim::CommandType>(type), arg};
	}

	Message encode_snapshot(const sim::PlayerView &view)
	{
		Writer writer;
		writer.u8(static_cast<uint8_t>(view.phase));
		writer.u16(view.round);
		writer.u8(view.steps_left);
		writer.u8(view.winner);
		for (const uint8_t card : view.hand) writer.u8(card);
		writer.u8(view.selected);
		writer.u8(view.drawn);
		writer.u8(view.announced);
		writer.boolean(view.swapped);
		writer.boolean(view.has_class);
		writer.u8(static_cast<uint8_t>(view.color));
		writer.i8(view.hp);
		writer.boolean(view.opponent_has_class);
		writer.u8(static_cast<uint8_t>(view.opponent_color));
		writer.i8(view.opponent_hp);
		writer.u8(view.opponent_announced);

		const sim::RoundResult &result = view.last_result;
		for (const auto &played : result.played)
			for (const uint8_t card : played) writer.u8(card);
		for (const uint8_t damage : result.damage) writer.u8(damage);
		for (const uint8_t healed : result.healed) writer.u8(healed);
		for (const int8_t hp : result.hp) writer.i8(hp);

		return make(MessageType::Snapshot, writer);
	}

	std::optional<sim::PlayerView> decode_snapshot(const Message &message)
	{
		if (message.type != MessageType::Snapshot) return std::nullopt;

		Reader reader(message.payload);
		sim::PlayerView view = {};
		view.phase = static_cast<sim::PHASE>(reader.bounded(static_cast<uint8_t>(sim::PHASE::BREAK)));
		view.round = reader.u16();
		view.steps_left = reader.u8();
		view.winner = reader.u8();
		for (uint8_t &card : view.hand) card = reader.u8();
		view.selected = reader.bounded(sim::PLAY_SIZE);
		view.drawn = reader.bounded(sim::HAND_SIZE);
		view.announced = reader.u8();
		view.swapped = reader.boolean();
		view.has_class = reader.boolean();
		view.color = static_cast<sim::COLOR>(reader.bounded(static_cast<uint8_t>(sim::COLOR::BLACK)));
		view.hp = reader.i8();
		view.opponent_has_class = reader.boolean();
		view.opponent_color = static_cast<sim::COLOR>(reader.bounded(static_cast<uint8_t>(sim::COLOR::BLACK)));
		view.opponent_hp = reader.i8();
		view.opponent_announced = reader.u8();

		sim::RoundResult &result = view.last_result;
		for (auto &played : result.played)
			for (uint8_t &card : played) card = reader.u8();
		for (uint8_t &damage : result.damage) damage = reader.u8();
		for (uint8_t &healed : result.healed) healed = reader.u8();
		for (int8_t &hp : result.hp) hp = reader.i8();

		if (!reader.ok()) return std::nullopt;
		return view;
	}
}
