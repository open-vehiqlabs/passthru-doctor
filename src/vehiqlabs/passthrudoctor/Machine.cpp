#include "vehiqlabs/passthrudoctor/Machine.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>
#include <array>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		struct Renamed final {
			wstring_view name;
			wstring_view for32Bit;
			wstring_view for64Bit;
		};

		constexpr array<Renamed, 2> renamedVariables = {{
			{L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432"},
			{L"CommonProgramFiles", L"CommonProgramFiles(x86)", L"CommonProgramW6432"},
		}};

		constexpr array<wstring_view, 6> unredirectedFolders = {L"catroot", L"catroot2", L"driverstore", LR"(drivers\etc)", L"logfiles", L"spool"};

		bool startsWithText(wstring_view text, wstring_view prefix)
		{
			return text.size() >= prefix.size() && sameText(text.substr(0, prefix.size()), prefix);
		}

		bool isUnredirected(wstring_view rest)
		{
			return ranges::any_of(unredirectedFolders, [rest](wstring_view folder) {
				return startsWithText(rest, folder) && (rest.size() == folder.size() || rest[folder.size()] == L'\\');
			});
		}

		bool isDefined(const Win32Api& api, wstring_view name)
		{
			const wstring variable(name);
			return api.getEnvironmentVariable(variable.c_str(), nullptr, 0) != 0;
		}
	}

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

	bool OsInfo::IsOwnView(RegistryView view) const
	{
		return (view == RegistryView::BITS_32) == (isWow64Process || !Is64Bit());
	}

	wstring OsInfo::Expand(const Win32Api& api, RegistryView view, wstring_view text) const
	{
		if (IsOwnView(view))
			return expandEnvironment(api, text);
		wstring source;
		size_t done = 0;
		for (size_t open = text.find(L'%'); open != wstring_view::npos; open = text.find(L'%', done)) {
			const size_t close = text.find(L'%', open + 1);
			if (close == wstring_view::npos)
				break;
			const wstring_view name = text.substr(open + 1, close - open - 1);
			const auto renamed = ranges::find_if(renamedVariables, [name](const Renamed& item) { return sameText(item.name, name); });
			source += text.substr(done, open - done);
			if (renamed != renamedVariables.end()) {
				source += L'%' + wstring(view == RegistryView::BITS_32 ? renamed->for32Bit : renamed->for64Bit) + L'%';
				done = close + 1;
			}
			else {
				done = isDefined(api, name) ? close + 1 : close;
				source += text.substr(open, done - open);
			}
		}
		source += text.substr(done);
		return expandEnvironment(api, source);
	}

	wstring OsInfo::FilePath(RegistryView view, wstring_view path) const
	{
		if (IsOwnView(view))
			return wstring(path);
		const bool isFor32Bit = view == RegistryView::BITS_32;
		const wstring system = windowsDirectory + LR"(\System32\)";
		const wstring native = windowsDirectory + LR"(\Sysnative\)";
		if (isFor32Bit && startsWithText(path, native))
			return system + wstring(path.substr(native.size()));
		if (!startsWithText(path, system) || (isFor32Bit && isUnredirected(path.substr(system.size()))))
			return wstring(path);
		const wstring_view folder = isFor32Bit ? LR"(\SysWOW64\)" : LR"(\Sysnative\)";
		return windowsDirectory + wstring(folder) + wstring(path.substr(system.size()));
	}

	bool OsInfo::IsHiddenFrom(RegistryView view, wstring_view path) const
	{
		return view == RegistryView::BITS_64 && Is64Bit() && startsWithText(path, windowsDirectory + LR"(\Sysnative\)");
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
