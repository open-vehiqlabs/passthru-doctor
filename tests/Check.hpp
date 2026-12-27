#pragma once

#include <source_location>
#include <string>
#include <string_view>

namespace tests {
	struct Settings final {
		std::wstring fakes;
		std::wstring tool;
		std::wstring peer;
		std::wstring scratch;
	};

	class Test final {
	public:
		Test(std::string_view name, void (*body)());
	};

	[[nodiscard]] const Settings& config();
	void expect(bool condition, std::source_location where = std::source_location::current());
	[[nodiscard]] std::wstring fake(std::wstring_view variant);
	[[nodiscard]] std::wstring scratchFile(std::wstring_view name);
	[[nodiscard]] bool contains(std::string_view text, std::string_view part);
}
