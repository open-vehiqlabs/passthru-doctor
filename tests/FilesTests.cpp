#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <utility>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		BOOL WINAPI noSize(HANDLE, PLARGE_INTEGER)
		{
			SetLastError(ERROR_ACCESS_DENIED);
			return FALSE;
		}

		BOOL WINAPI noRead(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)
		{
			SetLastError(ERROR_READ_FAULT);
			return FALSE;
		}

		BOOL WINAPI shortRead(HANDLE, LPVOID, DWORD, LPDWORD read, LPOVERLAPPED)
		{
			*read = 1;
			return TRUE;
		}

		DWORD WINAPI noExpansion(LPCWSTR, LPWSTR, DWORD)
		{
			return 0;
		}

		DWORD WINAPI changingExpansion(LPCWSTR, LPWSTR, DWORD size)
		{
			return size == 0 ? 8 : 3;
		}

		optional<FileProblem> problemOf(const Win32Api& api, wstring_view path, uint64_t limit = librarySizeLimit)
		{
			const auto file = readFile(api, path, limit);
			return file ? nullopt : optional<FileProblem>{file.error().problem};
		}

		const Test readsFiles{"files: reads a file and reports why it cannot", [] {
								  const auto found = readFile(systemApi(), fake(L"ok"), librarySizeLimit);
								  expect(found && !found->empty());
								  expect(problemOf(systemApi(), scratchFile(L"absent.dll")) == FileProblem::MISSING);
								  expect(problemOf(systemApi(), scratchFile(L"absent\\absent.dll")) == FileProblem::MISSING);
								  expect(problemOf(systemApi(), config().scratch) == FileProblem::UNREADABLE);
								  expect(problemOf(systemApi(), fake(L"ok"), 10) == FileProblem::TOO_LARGE);
								  Win32Api api;
								  api.getFileSize = &noSize;
								  const auto denied = readFile(api, fake(L"ok"), librarySizeLimit);
								  expect(!denied && denied.error().code == ERROR_ACCESS_DENIED);
								  api = Win32Api{};
								  api.readFile = &noRead;
								  expect(problemOf(api, fake(L"ok")) == FileProblem::UNREADABLE);
								  api.readFile = &shortRead;
								  expect(problemOf(api, fake(L"ok")) == FileProblem::UNREADABLE);
								  expect(fileExists(systemApi(), fake(L"ok")));
								  expect(!fileExists(systemApi(), scratchFile(L"absent.exe")));
							  }};

		const Test expandsPaths{"files: expands environment variables and tells complete paths", [] {
									const OsInfo os = realOs();
									expect(sameText(expandEnvironment(systemApi(), L"%SystemRoot%\\acme.dll"), os.windowsDirectory + L"\\acme.dll"));
									Win32Api api;
									api.expandEnvironment = &noExpansion;
									expect(expandEnvironment(api, L"%SystemRoot%") == L"%SystemRoot%");
									api.expandEnvironment = &changingExpansion;
									expect(expandEnvironment(api, L"%SystemRoot%") == L"%SystemRoot%");
									expect(isCompletePath(LR"(C:\Acme\acme32.dll)") && isCompletePath(L"C:/Acme/acme32.dll") &&
										   isCompletePath(LR"(\\server\acme32.dll)"));
									expect(!isCompletePath(L"acme32.dll") && !isCompletePath(L"C:") && !isCompletePath(L"C:acme32.dll"));
								}};

		const Test findsFolders{"files: finds the folder of a file, keeping the separator of a root", [] {
									const vector<pair<wstring_view, wstring_view>> cases = {
										{LR"(C:\Acme\acme32.dll)", LR"(C:\Acme)"},
										{LR"(C:\acme32.dll)", LR"(C:\)"},
										{L"C:/acme32.dll", L"C:/"},
										{LR"(\\?\C:\acme32.dll)", LR"(\\?\C:\)"},
										{LR"(\\?\C:\Acme\acme32.dll)", LR"(\\?\C:\Acme)"},
										{LR"(\\server\share\acme32.dll)", LR"(\\server\share\)"},
										{LR"(\\server\share\Acme\acme32.dll)", LR"(\\server\share\Acme)"},
										{LR"(\\server\acme32.dll)", LR"(\\server)"},
										{LR"(\\?\UNC\server\share\acme32.dll)", LR"(\\?\UNC\server\share\)"},
										{LR"(\\?\unc\server\share\Acme\acme32.dll)", LR"(\\?\unc\server\share\Acme)"},
										{LR"(\\?\UNC\server)", LR"(\\?\UNC)"},
										{LR"(ab\acme32.dll)", L"ab"},
										{LR"(\\server/share/acme32.dll)", LR"(\\server/share/)"},
										{L"acme32.dll", L""},
									};
									for (const auto& [path, folder] : cases)
										expect(folderOf(path) == folder);
								}};
	}
}
