#include "vehiqlabs/passthrudoctor/Options.hpp"

#include "vehiqlabs/passthrudoctor/Render.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <charconv>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		constexpr uint32_t mostSeconds = 600;

		optional<uintptr_t> decimal(wstring_view text)
		{
			const string digits = utf8(text);
			uintptr_t value = 0;
			const auto [end, error] = from_chars(digits.data(), digits.data() + digits.size(), value);
			if (error != errc{} || end != digits.data() + digits.size())
				return nullopt;
			return value;
		}

		expected<Options, string> probeOptions(span<const wstring_view> arguments)
		{
			const auto handle = arguments.size() == 3 ? decimal(arguments[2]) : nullopt;
			if (!handle)
				return unexpected{string("--probe is for PassThru Doctor's own use.")};
			Options out;
			out.isProbe = true;
			out.probeLibrary = arguments[1];
			out.probeOutput = *handle;
			return out;
		}

		bool applyValue(Options& out, wstring_view name, wstring_view value)
		{
			if (name == L"--open")
				out.open.emplace_back(value);
			else if (name == L"--for" && !out.program)
				out.program = wstring(value);
			else if (name == L"--timeout") {
				const auto seconds = decimal(value);
				if (!seconds || *seconds == 0 || *seconds > mostSeconds)
					return false;
				out.timeoutMs = static_cast<uint32_t>(*seconds) * 1000;
			}
			else
				return false;
			return true;
		}
	}

	expected<Options, string> parseOptions(span<const wstring_view> arguments)
	{
		if (!arguments.empty() && arguments[0] == L"--probe")
			return probeOptions(arguments);
		Options out;
		for (size_t index = 0; index < arguments.size(); ++index) {
			const wstring_view argument = arguments[index];
			const bool hasValue = index + 1 < arguments.size();
			if (argument == L"--json")
				out.wantsJson = true;
			else if (argument == L"--help" || argument == L"-h" || argument == L"/?")
				out.wantsHelp = true;
			else if (argument == L"--version")
				out.wantsVersion = true;
			else if (argument == L"--open-all")
				out.opensAll = true;
			else if (argument == L"--open" || argument == L"--for" || argument == L"--timeout") {
				if (!hasValue || !applyValue(out, argument, arguments[index + 1]))
					return unexpected{"The option " + utf8(argument) + " needs a valid value, and --for may appear once."};
				++index;
			}
			else
				return unexpected{"Unknown option " + utf8(argument) + "."};
		}
		return out;
	}

	string usage()
	{
		return string(toolName) + " " + string(toolVersion) + ", " + string(toolTagline) +
			   "\n"
			   "\n"
			   "Usage: passthru-doctor [options]\n"
			   "\n"
			   "Checks the pass-thru drivers registered on this PC and prints each problem it finds with a fix.\n"
			   "It never connects to a vehicle network and never sends a message to a vehicle.\n"
			   "\n"
			   "Options:\n"
			   "  --open NAME     Also check the device NAME: open it, read its versions and the battery\n"
			   "                  voltage, and close it. NAME is the device as the report names it.\n"
			   "                  Repeat the option to check more devices.\n"
			   "  --open-all      Check every device with an API 04.04 registration in the same way.\n"
			   "  --for PROGRAM   Tell whether PROGRAM (an .exe file) can use the installed drivers.\n"
			   "  --timeout SEC   Seconds a device check may take before it is stopped (1 to 600, default 20).\n"
			   "  --json          Print the report as JSON.\n"
			   "  --version       Print the version.\n"
			   "  --help          Print this help.\n"
			   "\n"
			   "Exit status: 0 when no error is found, 1 when errors are found, 2 when the command line is wrong\n"
			   "or the check cannot run.\n";
	}
}
