#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <string>

using namespace std;
using namespace vehiqlabs::passthrudoctor;
using namespace vehiqlabs::passthrudoctor::probe;

namespace tests {
	namespace {
		RunOutcome started(const Win32Api& api, const wstring& helper = config().tool)
		{
			return WinProber(api).Run(helper, fake(L"ok"), 30000);
		}

		BOOL WINAPI noPipe(PHANDLE, PHANDLE, LPSECURITY_ATTRIBUTES, DWORD)
		{
			SetLastError(ERROR_NOT_ENOUGH_MEMORY);
			return FALSE;
		}

		HANDLE WINAPI noFile(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
		{
			return INVALID_HANDLE_VALUE;
		}

		HANDLE WINAPI noJob(LPSECURITY_ATTRIBUTES, LPCWSTR)
		{
			return nullptr;
		}

		BOOL WINAPI noJobLimits(HANDLE, JOBOBJECTINFOCLASS, LPVOID, DWORD)
		{
			return FALSE;
		}

		BOOL WINAPI noInheritance(HANDLE, DWORD, DWORD)
		{
			return FALSE;
		}

		BOOL WINAPI sizelessAttributes(LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
		{
			*size = 0;
			return FALSE;
		}

		BOOL WINAPI failingAttributes(LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
		{
			*size = 64;
			return FALSE;
		}

		BOOL WINAPI noAttribute(LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD_PTR, PVOID, SIZE_T, PVOID, PSIZE_T)
		{
			return FALSE;
		}

		BOOL WINAPI noAssignment(HANDLE, HANDLE)
		{
			return FALSE;
		}

		DWORD WINAPI noResume(HANDLE)
		{
			return static_cast<DWORD>(-1);
		}

		BOOL WINAPI noRead(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)
		{
			return FALSE;
		}

		const Test reportsStartFailures{"probe: reports a helper that cannot start", [] {
											expect(!started(systemApi(), scratchFile(L"absent.exe")));
											Win32Api api;
											api.createPipe = &noPipe;
											const auto noMemory = started(api);
											expect(!noMemory && noMemory.error() == ERROR_NOT_ENOUGH_MEMORY);
											const auto startFails = [](const Win32Api& changed) { expect(!started(changed)); };
											api = Win32Api{};
											api.createFile = &noFile;
											startFails(api);
											api = Win32Api{};
											api.createJob = &noJob;
											startFails(api);
											api = Win32Api{};
											api.setJobInformation = &noJobLimits;
											startFails(api);
											api = Win32Api{};
											api.setHandleInformation = &noInheritance;
											startFails(api);
											api = Win32Api{};
											api.initializeAttributes = &sizelessAttributes;
											startFails(api);
											api.initializeAttributes = &failingAttributes;
											startFails(api);
											api = Win32Api{};
											api.updateAttribute = &noAttribute;
											startFails(api);
											api = Win32Api{};
											api.assignToJob = &noAssignment;
											startFails(api);
											api = Win32Api{};
											api.resumeThread = &noResume;
											startFails(api);
											api = Win32Api{};
											api.readFile = &noRead;
											const auto unread = started(api);
											expect(unread && unread->output.empty());
										}};

	}
}
