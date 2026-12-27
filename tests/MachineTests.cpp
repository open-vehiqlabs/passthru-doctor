#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Machine.hpp"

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
