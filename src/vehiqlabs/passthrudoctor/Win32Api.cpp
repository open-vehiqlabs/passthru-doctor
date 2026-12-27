#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

namespace vehiqlabs::passthrudoctor {
	FARPROC WINAPI procedureAddress(HMODULE module, LPCSTR name)
	{
		return GetProcAddress(module, name);
	}

	const Win32Api& systemApi()
	{
		static const Win32Api api{};
		return api;
	}
}
