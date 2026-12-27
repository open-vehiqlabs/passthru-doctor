#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	inline constexpr std::uint32_t defaultTimeoutMs = 20000;

	struct Options final {
		bool wantsJson = false;
		bool wantsHelp = false;
		bool wantsVersion = false;
		bool opensAll = false;
		std::vector<std::wstring> open;
		std::optional<std::wstring> program;
		std::uint32_t timeoutMs = defaultTimeoutMs;
		bool isProbe = false;
		std::wstring probeLibrary;
		std::uintptr_t probeOutput = 0;
	};

	[[nodiscard]] std::expected<Options, std::string> parseOptions(std::span<const std::wstring_view> arguments);
	[[nodiscard]] std::string usage();
}
