#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Console.hpp"
#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"

#include <string>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		BOOL WINAPI isConsole(HANDLE, LPDWORD mode)
		{
			*mode = ENABLE_PROCESSED_OUTPUT;
			return TRUE;
		}

		BOOL WINAPI acceptedConsole(HANDLE, const VOID*, DWORD length, LPDWORD written, LPVOID)
		{
			*written = length;
			return TRUE;
		}

		BOOL WINAPI refusedFile(HANDLE, LPCVOID, DWORD, LPDWORD written, LPOVERLAPPED)
		{
			*written = 0;
			return FALSE;
		}

		BOOL WINAPI shortFile(HANDLE, LPCVOID, DWORD length, LPDWORD written, LPOVERLAPPED)
		{
			*written = length - 1;
			return TRUE;
		}

		const Test writesOutput{"console: writes to a console, a pipe or a file", [] {
									HANDLE readEnd = nullptr;
									HANDLE writeEnd = nullptr;
									expect(CreatePipe(&readEnd, &writeEnd, nullptr, 0) != FALSE);
									const ScopedHandle reader(systemApi(), readEnd);
									const ScopedHandle writer(systemApi(), writeEnd);
									expect(writeOutput(systemApi(), writer.Get(), "report\n"));
									string read(7, '\0');
									DWORD count = 0;
									expect(ReadFile(reader.Get(), read.data(), 7, &count, nullptr) != FALSE && read == "report\n");
									Win32Api api;
									api.getConsoleMode = &isConsole;
									api.writeConsole = &acceptedConsole;
									expect(writeOutput(api, writer.Get(), "Acme \xc3\x84\n"));
									api = Win32Api{};
									api.writeFile = &refusedFile;
									expect(!writeOutput(api, writer.Get(), "report\n"));
									api.writeFile = &shortFile;
									expect(!writeOutput(api, writer.Get(), "report\n"));
								}};
	}
}
