#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/Command.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"
#include "vehiqlabs/passthrudoctor/Windows.hpp"

#include <algorithm>
#include <cstdio>
#include <print>
#include <span>
#include <vector>

using namespace std;

namespace tests {
	namespace {
		struct RegisteredTest final {
			string_view name;
			void (*body)() = nullptr;
		};

		vector<RegisteredTest>& tests()
		{
			static vector<RegisteredTest> all;
			return all;
		}

		Settings& mutableConfig()
		{
			static Settings chosen;
			return chosen;
		}

		int& failures()
		{
			static int count = 0;
			return count;
		}
	}

	Test::Test(string_view name, void (*body)())
	{
		tests().push_back({name, body});
	}

	const Settings& config()
	{
		return mutableConfig();
	}

	void expect(bool condition, source_location where)
	{
		if (condition)
			return;
		++failures();
		println(stderr, "  failed at {}:{}", where.file_name(), where.line());
	}

	wstring fake(wstring_view variant)
	{
		return config().fakes + L"\\fake-" + wstring(variant) + L".dll";
	}

	wstring scratchFile(wstring_view name)
	{
		return config().scratch + L"\\" + wstring(name);
	}

	bool contains(string_view text, string_view part)
	{
		return text.contains(part);
	}
}

int wmain(int count, wchar_t** values)
{
	using namespace vehiqlabs::passthrudoctor;
	if (!restrictLibrarySearch(systemApi()))
		return 1;
	tests::Settings& chosen = tests::mutableConfig();
	const span<wchar_t*> arguments(values, static_cast<size_t>(count));
	wstring filter;
	for (size_t index = 1; index + 1 < arguments.size(); index += 2) {
		const wstring_view name = arguments[index];
		wstring value = arguments[index + 1];
		ranges::replace(value, L'/', L'\\');
		if (name == L"--fakes")
			chosen.fakes = value;
		else if (name == L"--tool")
			chosen.tool = value;
		else if (name == L"--peer")
			chosen.peer = value;
		else if (name == L"--scratch")
			chosen.scratch = value;
		else if (name == L"--only")
			filter = value;
	}
	CreateDirectoryW(chosen.scratch.c_str(), nullptr);
	int run = 0;
	for (const auto& [name, body] : tests::tests()) {
		if (!filter.empty() && !name.contains(utf8(filter)))
			continue;
		const int before = tests::failures();
		body();
		++run;
		println(stderr, "{} {}", tests::failures() == before ? "ok  " : "FAIL", name);
	}
	println(stderr, "{} test(s), {} failure(s)", run, tests::failures());
	return tests::failures() == 0 && run > 0 ? 0 : 1;
}
