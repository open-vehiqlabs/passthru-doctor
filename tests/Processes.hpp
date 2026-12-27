#pragma once

#include "vehiqlabs/passthrudoctor/Windows.hpp"

#include <string>

namespace tests {
	struct Captured final {
		int exitCode = 0;
		std::string text;
	};

	[[nodiscard]] std::string drained(HANDLE pipe);
	[[nodiscard]] Captured started(const std::wstring& program, const std::wstring& arguments);
	void copyRuntime(const std::wstring& from, const std::wstring& to);
}
