#include "Processes.hpp"

#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"

#include <algorithm>
#include <array>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	string drained(HANDLE pipe)
	{
		string text;
		array<char, 4096> chunk{};
		DWORD count = 0;
		while (ReadFile(pipe, chunk.data(), static_cast<DWORD>(chunk.size()), &count, nullptr) != FALSE && count > 0)
			text.append(chunk.data(), count);
		return text;
	}

	Captured started(const wstring& program, const wstring& arguments)
	{
		SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
		HANDLE readEnd = nullptr;
		HANDLE writeEnd = nullptr;
		expect(CreatePipe(&readEnd, &writeEnd, &inheritable, 0) != FALSE);
		const ScopedHandle reader(systemApi(), readEnd);
		ScopedHandle writer(systemApi(), writeEnd);
		SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
		STARTUPINFOW startup{};
		startup.cb = sizeof(startup);
		startup.dwFlags = STARTF_USESTDHANDLES;
		startup.hStdOutput = writeEnd;
		startup.hStdError = writeEnd;
		wstring command = L"\"" + program + L"\" " + arguments;
		PROCESS_INFORMATION process{};
		expect(CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process) != FALSE);
		writer.Reset();
		Captured result;
		result.text = drained(reader.Get());
		WaitForSingleObject(process.hProcess, INFINITE);
		DWORD code = 0;
		GetExitCodeProcess(process.hProcess, &code);
		result.exitCode = static_cast<int>(code);
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return result;
	}

	void copyRuntime(const wstring& from, const wstring& to)
	{
		WIN32_FIND_DATAW found{};
		const HANDLE search = FindFirstFileW((from + L"\\clang_rt.*.dll").c_str(), &found);
		for (BOOL more = search != INVALID_HANDLE_VALUE; more != FALSE; more = FindNextFileW(search, &found))
			CopyFileW((from + L"\\" + found.cFileName).c_str(), (to + L"\\" + found.cFileName).c_str(), FALSE);
		if (search != INVALID_HANDLE_VALUE)
			FindClose(search);
	}
}
