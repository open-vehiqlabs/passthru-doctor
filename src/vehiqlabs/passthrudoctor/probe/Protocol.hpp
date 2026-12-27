#pragma once

#include "vehiqlabs/passthrudoctor/Report.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor::probe {
	inline constexpr std::string_view loadFailedRecord = "load-failed";
	inline constexpr std::string_view missingRecord = "missing";
	inline constexpr std::string_view callRecord = "call";
	inline constexpr std::string_view returnRecord = "return";
	inline constexpr std::string_view versionsRecord = "versions";
	inline constexpr std::string_view batteryRecord = "vbatt";
	inline constexpr std::string_view lastErrorRecord = "last-error";
	inline constexpr std::string_view doneRecord = "done";

	struct Trace final {
		std::optional<std::uint32_t> loadError;
		std::vector<std::string> missingFunctions;
		std::string pending;
		std::vector<CallResult> calls;
		std::optional<std::string> firmwareVersion;
		std::optional<std::string> libraryVersion;
		std::optional<std::string> apiVersion;
		std::optional<std::uint32_t> batteryMillivolts;
		bool isFinished = false;
	};

	[[nodiscard]] std::string record(std::string_view tag, std::string_view first = {}, std::string_view second = {}, std::string_view third = {});
	[[nodiscard]] std::string hex(std::string_view bytes);
	[[nodiscard]] std::expected<Trace, std::size_t> parseOutput(std::string_view output);
}
