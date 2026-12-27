#include "Check.hpp"
#include "Processes.hpp"
#include "Records.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;
using namespace vehiqlabs::passthrudoctor::probe;

namespace tests {
	namespace {
		constexpr uint32_t smokeTimeoutMs = 300;

		EntryReport probed(const Win32Api& api, wstring_view helper, wstring_view library, uint32_t timeoutMs = 30000)
		{
			EntryReport entry;
			entry.source = device(L"Acme - One", library);
			checkDevice(entry, WinProber(api).Run(helper, library, timeoutMs), timeoutMs);
			return entry;
		}

		EntryReport probed(wstring_view variant, uint32_t timeoutMs = 30000)
		{
			return probed(systemApi(), config().tool, fake(variant), timeoutMs);
		}

		// SAE J2534-1:2004 7.2.1
		// SAE J2534-1:2004 7.2.2
		// SAE J2534-1:2004 7.2.12
		// SAE J2534-1:2004 7.2.14.3
		// SAE J2534-1:2004 7.3.3
		const Test probesGoodDriver{"probe: checks a driver in a helper process", [] {
										const EntryReport entry = probed(L"ok");
										expect(entry.device && entry.device->outcome == DeviceOutcome::COMPLETED && entry.findings.empty());
										expect(entry.device->firmwareVersion == "2.1" && entry.device->apiVersion == "04.04" &&
											   entry.device->batteryMillivolts == 12600U);
										expect(probed(L"noisy").findings.empty());
										expect(config().tool.ends_with(helperName(nativeMachine())));
									}};

		vector<string> codes(const EntryReport& entry)
		{
			vector<string> found;
			found.reserve(entry.findings.size());
			for (const Finding& item : entry.findings)
				found.push_back(item.code);
			return found;
		}

		string output(wstring_view variant)
		{
			const auto run = WinProber(systemApi()).Run(config().tool, fake(variant), 30000);
			return run ? run->output : string{};
		}

		// SAE J2534-1:2004 7.2.13
		const Test probesFailingDrivers{"probe: reports each way a driver fails, and nothing else", [] {
											const vector<pair<wstring_view, vector<string>>> expected = {
												{L"not-connected", {"device-not-connected"}},
												{L"in-use", {"device-in-use"}},
												{L"failed", {"open-failed"}},
												{L"crash", {"driver-crashed"}},
												{L"exit", {"driver-ended"}},
												{L"volts", {"vbatt-units"}},
												{L"zero", {"vbatt-none"}},
												{L"unrounded", {"vbatt-not-rounded"}},
												{L"vbatt-unsupported", {"call-failed"}},
												{L"version-failed", {"call-failed"}},
												{L"api-0202", {"api-version-mismatch"}},
												{L"close-failed", {"call-failed"}},
												{L"strange-strings", {}},
												{L"init-fails", {"library-load-failed"}},
												{L"crash-unload", {"driver-crashed"}},
												{L"partial", {}},
												{L"decorated", {}},
												{L"runtime-load", {}},
												{L"runtime-load-plain", {}},
											};
											for (const auto& [variant, findings] : expected)
												expect(codes(probed(variant)) == findings);
											expect(codes(probed(L"hang", smokeTimeoutMs)) == vector<string>{"driver-hung"});
											expect(probed(L"failed").findings[0].problem.contains("the fake driver failed"));
											expect(probed(L"strange-strings").device->firmwareVersion == "\x01\xff");
											expect(probed(L"partial").device->outcome == DeviceOutcome::NOT_STARTED);
											expect(probed(L"decorated").device->outcome == DeviceOutcome::NOT_STARTED);
										}};

		const Test sendsKnownRecords{"probe: the helper sends the records the device tests use", [] {
										 expect(output(L"ok") == completeRun());
										 expect(output(L"not-connected") == failedOpen("8", "no device answers"));
										 expect(output(L"init-fails") == failedLoad("1114"));
									 }};

		const Test probesDriverAtRoot{"probe: checks a driver at the root of a drive and through an extended path", [] {
										  const DWORD drives = GetLogicalDrives();
										  wchar_t letter = L'Z';
										  while (letter > L'D' && (drives & (1U << static_cast<unsigned>(letter - L'A'))) != 0)
											  --letter;
										  const wstring drive = wstring(1, letter) + L":";
										  const wstring subst = realOs().windowsDirectory + LR"(\System32\subst.exe)";
										  expect(started(subst, drive + L" \"" + config().fakes + L"\"").exitCode == 0);
										  const auto atRoot = WinProber(systemApi()).Run(config().tool, drive + LR"(\fake-ok.dll)", 30000);
										  expect(started(subst, drive + L" /d").exitCode == 0);
										  expect(atRoot && atRoot->output == completeRun());
										  const auto extended = WinProber(systemApi()).Run(config().tool, LR"(\\?\)" + fake(L"ok"), 30000);
										  expect(extended && extended->output == completeRun());
									  }};

		const Test probesOtherBitness{"probe: checks a driver of the other bitness with the other helper", [] {
										  expect(!config().peer.empty());
										  const wstring helper =
											  config().peer + L"\\" +
											  wstring(helperName(sizeof(void*) == 8 ? IMAGE_FILE_MACHINE_I386 : IMAGE_FILE_MACHINE_AMD64));
										  const EntryReport entry = probed(systemApi(), helper, config().peer + LR"(\tests\fakes\fake-ok.dll)");
										  expect(entry.device->outcome == DeviceOutcome::COMPLETED && entry.findings.empty());
									  }};

		BOOL WINAPI endlessPeek(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD available, LPDWORD)
		{
			*available = 4096;
			return TRUE;
		}

		BOOL WINAPI endlessRead(HANDLE, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED)
		{
			ranges::fill(span(static_cast<char*>(buffer), size), 'x');
			*read = size;
			return TRUE;
		}

		const Test boundsOutput{"probe: reads at most the output limit of a helper", [] {
									Win32Api api;
									api.peekPipe = &endlessPeek;
									api.readFile = &endlessRead;
									const auto run = WinProber(api).Run(config().tool, fake(L"ok"), 30000);
									expect(run && run->output.size() >= outputLimit && run->output.size() < outputLimit + 4096);
								}};

		ULONGLONG& clockNow()
		{
			static ULONGLONG now = 0;
			return now;
		}

		int& waitCount()
		{
			static int count = 0;
			return count;
		}

		ULONGLONG WINAPI steppingClock()
		{
			return clockNow() += 1000;
		}

		DWORD WINAPI neverSignalled(HANDLE, DWORD)
		{
			++waitCount();
			return WAIT_TIMEOUT;
		}

		const Test timesOutByTheClock{"probe: stops a helper when the clock passes the timeout", [] {
										  Win32Api api;
										  api.wait = &neverSignalled;
										  api.tickCount = &steppingClock;
										  for (const auto& [timeoutMs, waits] : {pair{3000U, 4}, pair{1000U, 2}}) {
											  clockNow() = 0;
											  waitCount() = 0;
											  const auto run = WinProber(api).Run(config().tool, fake(L"hang"), timeoutMs);
											  expect(run && run->hasTimedOut && waitCount() == waits);
										  }
									  }};

		const Test quotesArguments{"probe: quotes command-line arguments", [] {
									   expect(quoteArgument(LR"(C:\Acme Tools\acme32.dll)") == LR"("C:\Acme Tools\acme32.dll")");
									   expect(quoteArgument(LR"(C:\Acme\)") == LR"("C:\Acme\\")");
									   expect(quoteArgument(LR"(a\"b)") == LR"("a\\\"b")");
								   }};
	}
}
