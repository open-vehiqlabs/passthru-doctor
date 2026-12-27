#include "vehiqlabs/passthrudoctor/Command.hpp"

#include "vehiqlabs/passthrudoctor/Application.hpp"
#include "vehiqlabs/passthrudoctor/Console.hpp"
#include "vehiqlabs/passthrudoctor/probe/Child.hpp"

#include <algorithm>
#include <string>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		constexpr DWORD longestPath = 32768;

		wstring ownDirectory(const Win32Api& api)
		{
			wstring path(longestPath, L'\0');
			path.resize(api.getModuleFileName(nullptr, path.data(), longestPath));
			return path.substr(0, min(path.rfind(L'\\'), path.size()));
		}

		int runChildOf(const Win32Api& api, const Options& chosen)
		{
			api.setErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
			HANDLE channel = ULongToHandle(static_cast<unsigned long>(chosen.probeOutput));
			api.setHandleInformation(channel, HANDLE_FLAG_INHERIT, 0);
			return probe::runChild(api, chosen.probeLibrary, channel);
		}
	}

	bool restrictLibrarySearch(const Win32Api& api)
	{
		return api.setDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32) != FALSE;
	}

	int runCommand(const Win32Api& api, span<const wstring_view> arguments, HANDLE output)
	{
		if (!restrictLibrarySearch(api)) {
			static_cast<void>(writeOutput(
				api, output, "PassThru Doctor cannot limit where Windows looks for DLLs (Windows error " + to_string(GetLastError()) + ").\n"));
			return exitUsage;
		}
		const auto chosen = parseOptions(arguments);
		if (!chosen) {
			static_cast<void>(writeOutput(api, output, chosen.error() + "\nRun passthru-doctor --help for help.\n"));
			return exitUsage;
		}
		if (chosen->isProbe)
			return runChildOf(api, *chosen);
		const auto os = queryOs(api);
		if (!os) {
			static_cast<void>(
				writeOutput(api, output, "PassThru Doctor cannot tell which kind of Windows this is (Windows error " + to_string(os.error()) + ").\n"));
			return exitUsage;
		}
		const WinRegistry source(api, HKEY_LOCAL_MACHINE, os->Is64Bit());
		const WinSignatureVerifier verifier(api);
		const probe::WinProber deviceProber(api);
		const CommandOutput result = runApplication(*chosen, Environment{api, source, verifier, deviceProber, *os, ownDirectory(api)});
		return writeOutput(api, output, result.text) ? result.exitCode : exitUsage;
	}
}
