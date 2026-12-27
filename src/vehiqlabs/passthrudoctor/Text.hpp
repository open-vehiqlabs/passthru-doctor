#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	[[nodiscard]] std::string utf8(std::wstring_view text);
	[[nodiscard]] std::wstring wide(std::string_view text);
	[[nodiscard]] std::string terminalSafe(std::string_view text);
	[[nodiscard]] std::string printable(std::string_view bytes);
	[[nodiscard]] std::string hexBytes(std::string_view bytes);
	[[nodiscard]] std::string hex32(std::uint32_t value);
	[[nodiscard]] std::string jsonString(std::string_view text);
	[[nodiscard]] std::string joinList(std::span<const std::string> items);
	[[nodiscard]] bool sameText(std::wstring_view left, std::wstring_view right);
}
