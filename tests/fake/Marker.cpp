#include "vehiqlabs/passthrudoctor/Windows.hpp"

#include <array>
#include <string>

using namespace std;

extern "C" DWORD WINAPI markerVersionSize(LPCWSTR, LPDWORD handle)
{
	*handle = 0;
	return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
	if (reason != DLL_PROCESS_ATTACH)
		return TRUE;
	array<wchar_t, MAX_PATH> path{};
	const DWORD length = GetModuleFileNameW(instance, path.data(), MAX_PATH);
	const wstring marker = wstring(path.data(), length) + L".loaded";
	const HANDLE file = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file != INVALID_HANDLE_VALUE)
		CloseHandle(file);
	return TRUE;
}
