#include "address.hpp"

#include <charconv>

namespace net
{
	std::optional<uint16_t> parse_port(std::string_view text)
	{
		unsigned value = 0;
		const char *end = text.data() + text.size();
		const auto [stop, error] = std::from_chars(text.data(), end, value);
		if (text.empty() || error != std::errc() || stop != end || value == 0 || value > UINT16_MAX) return std::nullopt;
		return static_cast<uint16_t>(value);
	}

	std::optional<Address> parse_address(std::string_view text)
	{
		const auto first = text.find_first_not_of(' ');
		if (first == std::string_view::npos) return std::nullopt;
		text = text.substr(first, text.find_last_not_of(' ') - first + 1);

		std::string_view host = text;
		std::optional<std::string_view> port_text;

		if (text.front() == '[')
		{
			const auto close = text.find(']');
			if (close == std::string_view::npos) return std::nullopt;
			host = text.substr(1, close - 1);
			const std::string_view rest = text.substr(close + 1);
			if (!rest.empty())
			{
				if (rest.front() != ':') return std::nullopt;
				port_text = rest.substr(1);
			}
		}
		else if (const auto colon = text.find(':'); colon != std::string_view::npos && text.find(':', colon + 1) == std::string_view::npos)
		{
			host = text.substr(0, colon);
			port_text = text.substr(colon + 1);
		}

		if (host.empty() || host.find(' ') != std::string_view::npos) return std::nullopt;
		uint16_t port = DEFAULT_PORT;
		if (port_text)
		{
			const std::optional<uint16_t> parsed = parse_port(*port_text);
			if (!parsed) return std::nullopt;
			port = *parsed;
		}
		return Address{std::string(host), port};
	}
}
