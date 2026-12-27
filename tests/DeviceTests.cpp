#include "Check.hpp"
#include "Records.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		using namespace probe;

		EntryReport checked(const RunOutcome& run)
		{
			EntryReport entry;
			entry.source = device(L"Acme - One", fake(L"ok"));
			checkDevice(entry, run, 20000);
			return entry;
		}

		EntryReport checked(string output, DWORD exitCode = 0, bool hasTimedOut = false)
		{
			return checked(RunOutcome{RunResult{hasTimedOut, exitCode, std::move(output)}});
		}

		const Test readsGoodDevice{"device: reads a device that answers", [] {
									   const EntryReport entry = checked(completeRun());
									   expect(entry.findings.empty() && entry.device->outcome == DeviceOutcome::COMPLETED &&
											  entry.device->calls.size() == 4);
									   expect(entry.device->firmwareVersion == "2.1" && entry.device->batteryMillivolts == 12600U);
								   }};

		const Test reportsEndings{
			"device: reports helpers that fail, hang, crash or end", [] {
				const EntryReport failed = checked(RunOutcome{unexpected{DWORD{ERROR_FILE_NOT_FOUND}}});
				expect(failed.device->outcome == DeviceOutcome::START_FAILED && has(failed.findings, "helper-failed"));
				const EntryReport hung = checked(record(callRecord, "PassThruOpen"), 1, true);
				expect(hung.device->outcome == DeviceOutcome::TIMED_OUT && contains(hung.findings[0].problem, "PassThruOpen within 20 seconds"));
				expect(checked(record(callRecord, "PassThruOpen"), 0xC0000000).device->outcome == DeviceOutcome::CRASHED);
				expect(checked(record(callRecord, "PassThruOpen"), 0xBFFFFFFF).device->outcome == DeviceOutcome::ENDED);
				const EntryReport crashed = checked(record(callRecord, "PassThruOpen"), EXCEPTION_ACCESS_VIOLATION);
				expect(crashed.device->outcome == DeviceOutcome::CRASHED && crashed.findings[0].level == Severity::ERROR);
				const EntryReport unloading = checked(completeRun(), EXCEPTION_ACCESS_VIOLATION);
				expect(unloading.findings[0].level == Severity::WARNING && contains(unloading.findings[0].problem, "unloading"));
				const EntryReport ended = checked(record(callRecord, "PassThruOpen"), 3);
				expect(ended.device->outcome == DeviceOutcome::ENDED && contains(ended.findings[0].problem, "during PassThruOpen (exit code 3)"));
				expect(contains(checked(completeRun(), 5).findings[0].problem, "during unloading"));
				expect(contains(checked("", 0).findings[0].problem, "during loading"));
				const EntryReport garbage = checked("noise\n");
				expect(garbage.device->outcome == DeviceOutcome::UNREADABLE && has(garbage.findings, "helper-output"));
			}};

		const Test reportsLoading{"device: reports drivers that do not load", [] {
									  expect(contains(checked(failedLoad("126")).findings[0].problem, "it does not search the folder of PassThru Doctor"));
									  expect(contains(checked(failedLoad("193")).findings[0].problem, "not built for"));
									  expect(contains(checked(failedLoad("1114")).findings[0].problem, "refused to start"));
									  const EntryReport denied = checked(failedLoad("5"));
									  expect(denied.device->outcome == DeviceOutcome::NOT_STARTED && contains(denied.findings[0].problem, "error 5)."));
									  const EntryReport missingOpen = checked(missingFunction("PassThruOpen"));
									  expect(missingOpen.device->outcome == DeviceOutcome::NOT_STARTED && missingOpen.findings.empty());
								  }};

		// SAE J2534-1:2004 7.2.1
		// SAE J2534-1:2004 10
		const Test reportsCalls{
			"device: reports failing calls", [] {
				const EntryReport absent = checked(failedOpen("8", "no device answers"));
				expect(absent.findings.size() == 1 && absent.findings[0].code == "device-not-connected" &&
					   absent.device->outcome == DeviceOutcome::COMPLETED);
				const EntryReport busy = checked(failedOpen("14", "no device answers"));
				expect(busy.findings.size() == 1 && busy.findings[0].code == "device-in-use");
				const EntryReport failed = checked(failedOpen("7", "no answer"));
				expect(failed.findings.size() == 1 && failed.findings[0].code == "open-failed" &&
					   contains(failed.findings[0].problem, R"(ERR_FAILED ("no answer"))"));
				expect(contains(checked(called("PassThruOpen", "99") + record(doneRecord)).findings[0].problem, "0x00000063."));
				expect(has(checked(called("PassThruOpen", "0") + called("PassThruClose", "8") + record(doneRecord)).findings, "call-failed"));
				expect(has(checked(completeRun("12600", "02.02")).findings, "api-version-mismatch"));
			}};

		// SAE J2534-1:2004 7.3.3
		const Test reportsBattery{"device: judges the battery voltage", [] {
									  expect(has(checked(completeRun("0")).findings, "vbatt-none"));
									  expect(!j2534::reportsVolts(0) && j2534::reportsVolts(99) && !j2534::reportsVolts(100));
									  expect(j2534::isRoundedToTenth(0) && !j2534::isRoundedToTenth(150));
									  expect(has(checked(completeRun("13")).findings, "vbatt-units"));
									  expect(has(checked(completeRun("99")).findings, "vbatt-units") &&
											 has(checked(completeRun("150")).findings, "vbatt-not-rounded"));
									  expect(checked(completeRun("100")).findings.empty() && checked(completeRun("48000")).findings.empty());
									  expect(has(checked(completeRun("12345")).findings, "vbatt-not-rounded"));
									  expect(checked(completeRun("24100")).findings.empty());
								  }};
	}
}
