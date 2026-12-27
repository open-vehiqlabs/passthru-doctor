#include "Check.hpp"
#include "Processes.hpp"
#include "Records.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <array>
#include <string>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		wstring plantedFolder(wstring_view name, const wstring& program)
		{
			const wstring folder = scratchFile(name);
			CreateDirectoryW(folder.c_str(), nullptr);
			copyRuntime(folderOf(program), folder);
			const wstring copy = folder + program.substr(folderOf(program).size());
			CopyFileW(program.c_str(), copy.c_str(), FALSE);
			return copy;
		}

		wstring plant(const wstring& program, wstring_view library)
		{
			const wstring planted = folderOf(program) + L"\\" + wstring(library);
			CopyFileW((config().fakes + L"\\marker.dll").c_str(), planted.c_str(), FALSE);
			DeleteFileW((planted + L".loaded").c_str());
			return planted + L".loaded";
		}

		const Test markerWorks{"planting: the marker DLL leaves a mark when it is loaded", [] {
								   const wstring program = plantedFolder(L"planted-control", config().tool);
								   const wstring mark = plant(program, L"control-marker.dll");
								   const HMODULE module = LoadLibraryExW((folderOf(program) + L"\\control-marker.dll").c_str(), nullptr, 0);
								   expect(module != nullptr && fileExists(systemApi(), mark));
								   FreeLibrary(module);
							   }};

		const Test helperIgnoresItsFolder{"planting: the helper does not load a driver's dependency from its own folder", [] {
											  const wstring helper = plantedFolder(L"planted-helper", config().tool);
											  const wstring mark = plant(helper, L"VERSION.dll");
											  const auto run = probe::WinProber(systemApi()).Run(helper, fake(L"ok"), 30000);
											  expect(run && run->output == completeRun() && !fileExists(systemApi(), mark));
										  }};

		const Test driverLoadsItsDependency{"planting: a driver loads a DLL from its own folder while it runs", [] {
												const wstring mark = config().fakes + L"\\fake-dependency.dll.loaded";
												for (const wstring_view variant : {L"runtime-load", L"runtime-load-plain"}) {
													DeleteFileW(mark.c_str());
													const auto run = probe::WinProber(systemApi()).Run(config().tool, fake(variant), 30000);
													expect(run && run->output == completeRun() && fileExists(systemApi(), mark));
												}
											}};

		const Test helperIgnoresItsFolderAtRunTime{"planting: a DLL that a driver loads while it runs is not taken from the helper's folder", [] {
													   const wstring helper = plantedFolder(L"planted-runtime", config().tool);
													   const wstring mark = plant(helper, L"fake-planted.dll");
													   const auto run = probe::WinProber(systemApi()).Run(helper, fake(L"runtime-load"), 30000);
													   expect(run && run->output == completeRun() && !fileExists(systemApi(), mark));
												   }};

		const Test verifierIgnoresItsFolder{
			"planting: signature checks do not load a crypto DLL from the program folder", [] {
				array<wchar_t, 32768> own{};
				GetModuleFileNameW(nullptr, own.data(), static_cast<DWORD>(own.size()));
				const wstring tests = plantedFolder(L"planted-tests", own.data());
				const wstring mark = plant(tests, L"CRYPTBASE.dll");
				const wstring arguments = L"--fakes \"" + config().fakes + L"\" --tool \"" + config().tool + L"\" --scratch \"" +
										  scratchFile(L"planted-scratch") + L"\" --only \"signature: verifies embedded\"";
				const Captured run = started(tests, arguments);
				expect(run.exitCode == 0 && run.text.contains("1 test(s), 0 failure(s)") && !fileExists(systemApi(), mark));
			}};
	}
}
