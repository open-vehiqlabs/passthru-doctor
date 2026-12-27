#include "vehiqlabs/passthrudoctor/Machine.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

using namespace std;

namespace vehiqlabs::passthrudoctor {
	bool OsInfo::Is64Bit() const
	{
		return nativeMachine == IMAGE_FILE_MACHINE_AMD64 || nativeMachine == IMAGE_FILE_MACHINE_ARM64;
	}

	bool OsInfo::ViewAccepts(RegistryView view, uint16_t machine) const
	{
		if (view == RegistryView::BITS_32)
			return machine == IMAGE_FILE_MACHINE_I386;
		return machine == IMAGE_FILE_MACHINE_AMD64 || (machine == IMAGE_FILE_MACHINE_ARM64 && nativeMachine == IMAGE_FILE_MACHINE_ARM64);
	}

	wstring OsInfo::FilePath(RegistryView view, wstring_view path) const
	{
		const wstring system = windowsDirectory + LR"(\System32\)";
		const bool isInSystem = path.size() >= system.size() && sameText(path.substr(0, system.size()), system);
		const bool isOwnView = (view == RegistryView::BITS_32) == (isWow64Process || !Is64Bit());
		if (!isInSystem || isOwnView)
			return wstring(path);
		const wstring_view folder = view == RegistryView::BITS_32 ? LR"(\SysWOW64\)" : LR"(\Sysnative\)";
		return windowsDirectory + wstring(folder) + wstring(path.substr(system.size()));
	}

	expected<OsInfo, DWORD> queryOs(const Win32Api& api)
	{
		USHORT process = 0;
		USHORT native = 0;
		if (api.isWow64Process2(GetCurrentProcess(), &process, &native) == FALSE)
			return unexpected{GetLastError()};
		wstring windowsFolder(MAX_PATH, L'\0');
		const UINT length = api.getWindowsDirectory(windowsFolder.data(), MAX_PATH);
		if (length == 0 || length >= MAX_PATH)
			return unexpected{DWORD{ERROR_BAD_PATHNAME}};
		windowsFolder.resize(length);
		return OsInfo{native, process != IMAGE_FILE_MACHINE_UNKNOWN, windowsFolder};
	}

	string machineName(uint16_t machine)
	{
		switch (machine) {
		case IMAGE_FILE_MACHINE_I386:
			return "x86";
		case IMAGE_FILE_MACHINE_AMD64:
			return "x64";
		case IMAGE_FILE_MACHINE_ARM64:
			return "ARM64";
		case IMAGE_FILE_MACHINE_ARMNT:
			return "ARM";
		default:
			return "machine " + hex32(machine);
		}
	}

	string_view viewName(RegistryView view)
	{
		return view == RegistryView::BITS_32 ? "32-bit" : "64-bit";
	}

	wstring_view helperName(uint16_t machine)
	{
		switch (machine) {
		case IMAGE_FILE_MACHINE_I386:
			return L"passthru-doctor-x86.exe";
		case IMAGE_FILE_MACHINE_AMD64:
			return L"passthru-doctor.exe";
		default:
			return {};
		}
	}
}
