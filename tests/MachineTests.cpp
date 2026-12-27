#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/Machine.hpp"

#include <algorithm>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		BOOL WINAPI noWow64(HANDLE, USHORT*, USHORT*)
		{
			return FALSE;
		}

		UINT WINAPI noDirectory(LPWSTR, UINT)
		{
			return 0;
		}

		UINT WINAPI longDirectory(LPWSTR, UINT)
		{
			return MAX_PATH;
		}

		DWORD WINAPI rootOnly(LPCWSTR source, LPWSTR target, DWORD size)
		{
			wstring out(source);
			const wstring_view root = L"%SystemRoot%";
			for (size_t at = out.find(root); at != wstring::npos; at = out.find(root, at))
				out.replace(at, root.size(), LR"(C:\Windows)");
			const auto needed = static_cast<DWORD>(out.size() + 1);
			if (size >= needed)
				ranges::copy(out.c_str(), out.c_str() + needed, target);
			return needed;
		}

		DWORD WINAPI rootAndSelf(LPCWSTR name, LPWSTR, DWORD)
		{
			const wstring_view text(name);
			return text == L"SystemRoot" || text == L"Self" ? 11 : 0;
		}

		const Test namesMachines{"machine: names machines, views and helpers", [] {
									 expect(machineName(IMAGE_FILE_MACHINE_I386) == "x86");
									 expect(machineName(IMAGE_FILE_MACHINE_AMD64) == "x64");
									 expect(machineName(IMAGE_FILE_MACHINE_ARM64) == "ARM64");
									 expect(machineName(IMAGE_FILE_MACHINE_ARMNT) == "ARM");
									 expect(machineName(0x1234) == "machine 0x00001234");
									 expect(viewName(RegistryView::BITS_32) == "32-bit");
									 expect(viewName(RegistryView::BITS_64) == "64-bit");
									 expect(helperName(IMAGE_FILE_MACHINE_I386) == L"passthru-doctor-x86.exe");
									 expect(helperName(IMAGE_FILE_MACHINE_AMD64) == L"passthru-doctor.exe");
									 expect(helperName(IMAGE_FILE_MACHINE_ARM64).empty());
								 }};

		const Test acceptsMachines{"machine: each registry view accepts the machines its programs load", [] {
									   const OsInfo x64 = x64Os();
									   const OsInfo arm64{IMAGE_FILE_MACHINE_ARM64, false, L"C:\\Windows"};
									   const OsInfo x86{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
									   expect(x64.Is64Bit() && arm64.Is64Bit() && !x86.Is64Bit());
									   expect(x64.ViewAccepts(RegistryView::BITS_32, IMAGE_FILE_MACHINE_I386));
									   expect(!x64.ViewAccepts(RegistryView::BITS_32, IMAGE_FILE_MACHINE_AMD64));
									   expect(x64.ViewAccepts(RegistryView::BITS_64, IMAGE_FILE_MACHINE_AMD64));
									   expect(!x64.ViewAccepts(RegistryView::BITS_64, IMAGE_FILE_MACHINE_ARM64));
									   expect(arm64.ViewAccepts(RegistryView::BITS_64, IMAGE_FILE_MACHINE_ARM64));
									   expect(!arm64.ViewAccepts(RegistryView::BITS_64, IMAGE_FILE_MACHINE_I386));
								   }};

		const Test mapsSystemFolders{"machine: maps System32 to the folder the other bitness sees", [] {
										 const OsInfo native = x64Os();
										 const OsInfo wow64{IMAGE_FILE_MACHINE_AMD64, true, L"C:\\Windows"};
										 const OsInfo x86{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
										 const wstring_view path = LR"(C:\WINDOWS\system32\acme32.dll)";
										 expect(native.FilePath(RegistryView::BITS_32, path) == LR"(C:\Windows\SysWOW64\acme32.dll)");
										 expect(native.FilePath(RegistryView::BITS_64, path) == path);
										 expect(wow64.FilePath(RegistryView::BITS_64, path) == LR"(C:\Windows\Sysnative\acme32.dll)");
										 expect(wow64.FilePath(RegistryView::BITS_32, path) == path);
										 expect(x86.FilePath(RegistryView::BITS_32, path) == path);
										 expect(native.FilePath(RegistryView::BITS_32, LR"(C:\Acme\acme32.dll)") == LR"(C:\Acme\acme32.dll)");
										 expect(native.FilePath(RegistryView::BITS_32, L"C:\\") == L"C:\\");
									 }};

		const Test followsRedirector{
			"machine: keeps the folders the redirector leaves alone and maps Sysnative", [] {
				const OsInfo native = x64Os();
				const OsInfo wow64{IMAGE_FILE_MACHINE_AMD64, true, L"C:\\Windows"};
				for (const wstring_view folder : {L"catroot", L"CatRoot2", L"DriverStore", LR"(drivers\etc)", L"LogFiles", L"spool"}) {
					const wstring path = LR"(C:\Windows\System32\)" + wstring(folder) + LR"(\acme32.dll)";
					expect(native.FilePath(RegistryView::BITS_32, path) == path);
				}
				expect(native.FilePath(RegistryView::BITS_32, LR"(C:\Windows\System32\drivers\acme32.dll)") ==
					   LR"(C:\Windows\SysWOW64\drivers\acme32.dll)");
				expect(native.FilePath(RegistryView::BITS_32, LR"(C:\Windows\System32\spoolsv\acme32.dll)") ==
					   LR"(C:\Windows\SysWOW64\spoolsv\acme32.dll)");
				expect(native.FilePath(RegistryView::BITS_32, LR"(C:\Windows\System32\spool)") == LR"(C:\Windows\System32\spool)");
				expect(native.FilePath(RegistryView::BITS_32, LR"(C:\Windows\System32\DRIVERS\ETC)") == LR"(C:\Windows\System32\DRIVERS\ETC)");
				expect(native.FilePath(RegistryView::BITS_32, LR"(C:\WINDOWS\sysnative\acme.dll)") == LR"(C:\Windows\System32\acme.dll)");
				expect(native.FilePath(RegistryView::BITS_64, LR"(C:\Windows\Sysnative\acme.dll)") == LR"(C:\Windows\Sysnative\acme.dll)");
				expect(wow64.FilePath(RegistryView::BITS_64, LR"(C:\Windows\System32\spool\acme.dll)") == LR"(C:\Windows\Sysnative\spool\acme.dll)");
				const OsInfo x86{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				const wstring_view hidden = LR"(C:\WINDOWS\SYSNATIVE\acme.dll)";
				expect(native.IsHiddenFrom(RegistryView::BITS_64, hidden) && wow64.IsHiddenFrom(RegistryView::BITS_64, hidden));
				expect(!native.IsHiddenFrom(RegistryView::BITS_32, hidden) && !x86.IsHiddenFrom(RegistryView::BITS_64, hidden));
				expect(!native.IsHiddenFrom(RegistryView::BITS_64, LR"(C:\Windows\System32\acme.dll)"));
			}};

		const Test expandsForEachView{
			"machine: expands the folders of Program Files as the programs of the view see them", [] {
				const OsInfo native = x64Os();
				const OsInfo wow64{IMAGE_FILE_MACHINE_AMD64, true, L"C:\\Windows"};
				const OsInfo x86{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				Win32Api api;
				api.expandEnvironment = &rootOnly;
				api.getEnvironmentVariable = &rootAndSelf;
				const auto in32 = [&native, &api](wstring_view text) { return native.Expand(api, RegistryView::BITS_32, text); };
				expect(in32(LR"(%programfiles%\Acme\acme32.dll)") == LR"(%ProgramFiles(x86)%\Acme\acme32.dll)");
				expect(in32(LR"(%COMMONPROGRAMFILES%\Acme\acme32.dll)") == LR"(%CommonProgramFiles(x86)%\Acme\acme32.dll)");
				expect(in32(LR"(%ProgramFiles(x86)%\a.dll)") == LR"(%ProgramFiles(x86)%\a.dll)");
				expect(in32(LR"(%ProgramW6432%\a.dll)") == LR"(%ProgramW6432%\a.dll)");
				expect(in32(LR"(%SystemRoot%\System32\a.dll)") == LR"(C:\Windows\System32\a.dll)");
				expect(in32(LR"(%Acme%ProgramFiles%\a.dll)") == LR"(%Acme%ProgramFiles(x86)%\a.dll)");
				expect(in32(LR"(%SystemRoot%ProgramFiles%\a.dll)") == LR"(C:\WindowsProgramFiles%\a.dll)");
				expect(in32(LR"(%%ProgramFiles%)") == LR"(%%ProgramFiles(x86)%)");
				expect(in32(LR"(%Self%ProgramFiles%\a.dll)") == LR"(%Self%ProgramFiles%\a.dll)");
				expect(in32(LR"(C:\100%\%ProgramFiles)") == LR"(C:\100%\%ProgramFiles)");
				expect(in32(L"").empty());
				expect(wow64.Expand(api, RegistryView::BITS_64, LR"(%ProgramFiles%\a.dll)") == LR"(%ProgramW6432%\a.dll)");
				expect(wow64.Expand(api, RegistryView::BITS_64, LR"(%CommonProgramFiles%\a.dll)") == LR"(%CommonProgramW6432%\a.dll)");
				for (const OsInfo& own : {native, wow64, x86}) {
					const RegistryView view = own.Is64Bit() && !own.isWow64Process ? RegistryView::BITS_64 : RegistryView::BITS_32;
					expect(own.IsOwnView(view) && own.Expand(api, view, LR"(%ProgramFiles%\a.dll)") == LR"(%ProgramFiles%\a.dll)");
				}
				expect(!native.IsOwnView(RegistryView::BITS_32) && !wow64.IsOwnView(RegistryView::BITS_64));
				const wstring expected = expandEnvironment(systemApi(), LR"(%ProgramFiles(x86)%\Acme\acme32.dll)");
				expect(native.Expand(systemApi(), RegistryView::BITS_32, LR"(%ProgramFiles%\Acme\acme32.dll)") == expected);
				expect(expected.ends_with(LR"( (x86)\Acme\acme32.dll)"));
			}};

		const Test queriesOs{"machine: reads the architecture of Windows", [] {
								 const auto os = queryOs(systemApi());
								 expect(os.has_value() && os->nativeMachine != 0 && !os->windowsDirectory.empty());
								 Win32Api api;
								 api.isWow64Process2 = &noWow64;
								 expect(!queryOs(api).has_value());
								 api = Win32Api{};
								 api.getWindowsDirectory = &noDirectory;
								 expect(!queryOs(api).has_value());
								 api.getWindowsDirectory = &longDirectory;
								 expect(!queryOs(api).has_value());
							 }};
	}
}
