#pragma once

#include <string>
#include <string_view>

namespace tests {
	[[nodiscard]] std::string called(std::string_view function, std::string_view code);
	[[nodiscard]] std::string completeRun(std::string_view millivolts = "12600", std::string_view api = "04.04");
	[[nodiscard]] std::string failedOpen(std::string_view code, std::string_view lastError);
	[[nodiscard]] std::string failedLoad(std::string_view error);
	[[nodiscard]] std::string missingFunction(std::string_view name);
}
