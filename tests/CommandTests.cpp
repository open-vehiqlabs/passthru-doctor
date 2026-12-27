#include "Check.hpp"
#include "Processes.hpp"
#include "Records.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Application.hpp"
#include "vehiqlabs/passthrudoctor/Command.hpp"
#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"

#include <array>
#include <string>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		BOOL WINAPI noDllDirectories(DWORD)
		{
			SetLastError(ERROR_INVALID_PARAMETER);
			return FALSE;
		}

		BOOL WINAPI onlySystemFolder(DWORD flags)
		{
			SetLastError(ERROR_INVALID_PARAMETER);
			return flags == LOAD_LIBRARY_SEARCH_SYSTEM32 ? SetDefaultDllDirectories(flags) : FALSE;
		}

		DLL_DIRECTORY_COOKIE WINAPI noDllDirectory(PCWSTR)
		{
			SetLastError(ERROR_FILE_NOT_FOUND);
			return nullptr;
		}

		BOOL WINAPI noWow64(HANDLE, USHORT*, USHORT*)
		{
			SetLastError(ERROR_ACCESS_DENIED);
			return FALSE;
		}

		BOOL WINAPI refusedFile(HANDLE, LPCVOID, DWORD, LPDWORD written, LPOVERLAPPED)
		{
			*written = 0;
			return FALSE;
		}

		Captured commanded(const Win32Api& api, vector<wstring> arguments)
		{
			HANDLE readEnd = nullptr;
			HANDLE writeEnd = nullptr;
			expect(CreatePipe(&readEnd, &writeEnd, nullptr, 1U << 20U) != FALSE);
			const ScopedHandle reader(systemApi(), readEnd);
			ScopedHandle writer(systemApi(), writeEnd);
			for (wstring& argument : arguments)
				if (argument == L"{pipe}")
					argument = to_wstring(HandleToULong(writeEnd));
			const vector<wstring_view> views(arguments.begin(), arguments.end());
			Captured result;
			result.exitCode = runCommand(api, views, writer.Get());
			writer.Reset();
			result.text = drained(reader.Get());
			return result;
		}

		const Test runsCommands{"command: runs the command line and writes the report", [] {
									const Captured wrong = commanded(systemApi(), {L"--fast"});
									expect(wrong.exitCode == exitUsage && contains(wrong.text, "Unknown option --fast."));
									const Captured version = commanded(systemApi(), {L"--version"});
									expect(version.exitCode == exitClean && version.text.starts_with("PassThru Doctor "));
									const Captured report = commanded(systemApi(), {L"--json"});
									expect(report.exitCode != exitUsage && contains(report.text, R"("registrations")"));
									Win32Api api;
									api.isWow64Process2 = &noWow64;
									const Captured unknown = commanded(api, {});
									expect(unknown.exitCode == exitUsage && contains(unknown.text, "(Windows error 5)"));
									api = Win32Api{};
									api.writeFile = &refusedFile;
									expect(commanded(api, {L"--version"}).exitCode == exitUsage);
									api = Win32Api{};
									api.setDefaultDllDirectories = &noDllDirectories;
									const Captured unprotected = commanded(api, {L"--version"});
									expect(unprotected.exitCode == exitUsage && unprotected.text.contains("(Windows error 87)"));
								}};

		const Test runsHelper{"command: runs as the helper of a device check", [] {
								  Win32Api api;
								  api.setDefaultDllDirectories = &onlySystemFolder;
								  expect(commanded(api, {L"--probe", fake(L"ok"), L"{pipe}"}).text == failedLoad("87"));
								  api = Win32Api{};
								  api.addDllDirectory = &noDllDirectory;
								  expect(commanded(api, {L"--probe", fake(L"ok"), L"{pipe}"}).text == failedLoad("2"));
								  const Captured helper = commanded(systemApi(), {L"--probe", fake(L"ok"), L"{pipe}"});
								  expect(helper.exitCode == 0 && helper.text.ends_with("done\n"));
							  }};

		const Test runsProgram{"command: runs as a Windows program", [] {
								   const Captured version = started(config().tool, L"--version");
								   expect(version.exitCode == exitClean && version.text.starts_with("PassThru Doctor "));
								   expect(started(config().tool, L"--fast").exitCode == exitUsage);
							   }};
	}
}
