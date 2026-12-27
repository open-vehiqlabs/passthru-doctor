#include "vehiqlabs/passthrudoctor/Windows.hpp"

#include <winver.h>

#include <array>
#include <cstdio>
#include <string>
#include <string_view>

using namespace std;

namespace {
	enum class Behaviour : unsigned char {
		OK,
		NOT_CONNECTED,
		IN_USE,
		FAILED,
		CRASH,
		HANG,
		EXIT,
		VOLTS,
		ZERO,
		UNROUNDED,
		VBATT_UNSUPPORTED,
		VERSION_FAILED,
		API_0202,
		CLOSE_FAILED,
		STRANGE_STRINGS,
		INIT_FAILS,
		NOISY,
		CRASH_UNLOAD,
		RUNTIME_LOAD,
		RUNTIME_LOAD_PLAIN,
	};

	constexpr array<wstring_view, 20> names = {
		L"fake-ok.dll",
		L"fake-not-connected.dll",
		L"fake-in-use.dll",
		L"fake-failed.dll",
		L"fake-crash.dll",
		L"fake-hang.dll",
		L"fake-exit.dll",
		L"fake-volts.dll",
		L"fake-zero.dll",
		L"fake-unrounded.dll",
		L"fake-vbatt-unsupported.dll",
		L"fake-version-failed.dll",
		L"fake-api-0202.dll",
		L"fake-close-failed.dll",
		L"fake-strange-strings.dll",
		L"fake-init-fails.dll",
		L"fake-noisy.dll",
		L"fake-crash-unload.dll",
		L"fake-runtime-load.dll",
		L"fake-runtime-load-plain.dll",
	};

	Behaviour& current()
	{
		static Behaviour chosen = Behaviour::OK;
		return chosen;
	}

	wstring& ownFolder()
	{
		static wstring folder;
		return folder;
	}

	Behaviour fromName(HINSTANCE instance)
	{
		array<wchar_t, MAX_PATH> path{};
		const DWORD length = GetModuleFileNameW(instance, path.data(), MAX_PATH);
		const wstring_view full(path.data(), length);
		ownFolder() = wstring(full.substr(0, full.rfind(L'\\')));
		const wstring_view file = full.substr(full.rfind(L'\\') + 1);
		for (size_t index = 0; index < names.size(); ++index)
			if (CompareStringOrdinal(file.data(), static_cast<int>(file.size()), names[index].data(), static_cast<int>(names[index].size()), TRUE) ==
				CSTR_EQUAL)
				return static_cast<Behaviour>(index);
		return Behaviour::OK;
	}

	void copy(char* target, string_view text)
	{
		for (const char character : text)
			*target++ = character;
		*target = '\0';
	}

	constexpr long statusNoerror = 0x00;
	constexpr long errNotSupported = 0x01;
	constexpr long errFailed = 0x07;
	constexpr long errDeviceNotConnected = 0x08;
	constexpr long errDeviceInUse = 0x0E;
	constexpr long errInvalidIoctlId = 0x0F;

	long loadDependency(bool setsFolder)
	{
		if (setsFolder)
			SetDllDirectoryW(ownFolder().c_str());
		static_cast<void>(LoadLibraryW(L"fake-planted.dll"));
		return LoadLibraryW(L"fake-dependency.dll") == nullptr ? errFailed : statusNoerror;
	}

	constexpr unsigned long readVbatt = 0x03;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
		current() = fromName(instance);
	if (reason == DLL_PROCESS_DETACH && current() == Behaviour::CRASH_UNLOAD)
		RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
	return reason != DLL_PROCESS_ATTACH || current() != Behaviour::INIT_FAILS ? TRUE : FALSE;
}

extern "C" long WINAPI PassThruOpen(void*, unsigned long* device)
{
	DWORD versionHandle = 0;
	static_cast<void>(GetFileVersionInfoSizeW(L"", &versionHandle));
	switch (current()) {
	case Behaviour::NOT_CONNECTED:
		return errDeviceNotConnected;
	case Behaviour::IN_USE:
		return errDeviceInUse;
	case Behaviour::FAILED:
		return errFailed;
	case Behaviour::CRASH:
		RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
		return errFailed;
	case Behaviour::HANG:
		Sleep(INFINITE);
		return errFailed;
	case Behaviour::EXIT:
		ExitProcess(3);
	case Behaviour::RUNTIME_LOAD:
	case Behaviour::RUNTIME_LOAD_PLAIN:
		if (loadDependency(current() == Behaviour::RUNTIME_LOAD) != statusNoerror)
			return errFailed;
		break;
	case Behaviour::NOISY:
		fputs("noise from the driver\n", stdout);
		fflush(stdout);
		break;
	default:
		break;
	}
	*device = 1;
	return statusNoerror;
}

extern "C" long WINAPI PassThruClose(unsigned long)
{
	return current() == Behaviour::CLOSE_FAILED ? errDeviceNotConnected : statusNoerror;
}

extern "C" long WINAPI PassThruReadVersion(unsigned long, char* firmware, char* dll, char* api)
{
	if (current() == Behaviour::VERSION_FAILED)
		return errFailed;
	copy(firmware, current() == Behaviour::STRANGE_STRINGS ? "\x01\xff" : "2.1");
	copy(dll, "1.0.7");
	copy(api, current() == Behaviour::API_0202 ? "02.02" : "04.04");
	return statusNoerror;
}

extern "C" long WINAPI PassThruGetLastError(char* description)
{
	if (current() == Behaviour::VERSION_FAILED)
		return errFailed;
	copy(description, current() == Behaviour::FAILED ? "the fake driver failed" : "no device answers");
	return statusNoerror;
}

extern "C" long WINAPI PassThruIoctl(unsigned long, unsigned long id, void*, void* output)
{
	if (id != readVbatt || current() == Behaviour::VBATT_UNSUPPORTED)
		return errInvalidIoctlId;
	const Behaviour chosen = current();
	unsigned long millivolts = 12600;
	if (chosen == Behaviour::VOLTS)
		millivolts = 13;
	else if (chosen == Behaviour::ZERO)
		millivolts = 0;
	else if (chosen == Behaviour::UNROUNDED)
		millivolts = 12345;
	*static_cast<unsigned long*>(output) = millivolts;
	return statusNoerror;
}

extern "C" long WINAPI PassThruConnect(unsigned long, unsigned long, unsigned long, unsigned long, unsigned long*)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruDisconnect(unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruReadMsgs(unsigned long, void*, unsigned long*, unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruWriteMsgs(unsigned long, void*, unsigned long*, unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruStartPeriodicMsg(unsigned long, void*, unsigned long*, unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruStopPeriodicMsg(unsigned long, unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruStartMsgFilter(unsigned long, unsigned long, void*, void*, void*, unsigned long*)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruStopMsgFilter(unsigned long, unsigned long)
{
	return errNotSupported;
}

extern "C" long WINAPI PassThruSetProgrammingVoltage(unsigned long, unsigned long, unsigned long)
{
	return errNotSupported;
}
