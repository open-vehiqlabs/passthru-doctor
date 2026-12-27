#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"
#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		constexpr DWORD exceptionCodes = 0xC0000000;
		const string updateDriver = "Update the driver from the vendor's website. If it happens again, send this report to the vendor.";

		string loadProblem(uint32_t error)
		{
			const string code = "Windows could not load the driver DLL (Windows error " + to_string(error) + ")";
			if (error == ERROR_MOD_NOT_FOUND)
				return code +
					   ": a DLL that the driver needs is missing. The helper looks for the DLLs a driver imports or loads while it runs only in "
					   "the folder of the driver, in folders the driver adds itself, and in System32; it does not search the folder of PassThru Doctor, "
					   "the current folder or PATH.";
			if (error == ERROR_BAD_EXE_FORMAT)
				return code + ": the DLL is not built for this kind of program.";
			if (error == ERROR_DLL_INIT_FAILED)
				return code + ": the driver refused to start.";
			return code + ".";
		}

		string failure(const CallResult& call)
		{
			const string text = call.lastError.empty() ? "" : " (\"" + printable(call.lastError) + "\")";
			return call.function + " failed with " + j2534::errorName(call.code) + text + ".";
		}

		// SAE J2534-1:2004 7.2.1
		void checkOpen(EntryReport& entry, const CallResult& call)
		{
			if (call.code == j2534::errDeviceNotConnected)
				entry.findings.push_back({Severity::WARNING, "device-not-connected", failure(call) + " The device is not connected to the PC.",
										  "Connect the device to the PC and power it, then run the check again."});
			else if (call.code == j2534::errDeviceInUse)
				entry.findings.push_back({Severity::WARNING, "device-in-use", failure(call) + " Another program has the device open.",
										  "Close other diagnostic programs, then run the check again."});
			else
				entry.findings.push_back({Severity::ERROR, "open-failed", failure(call),
										  "Reconnect the device and run the check again. If it fails again, reinstall the driver."});
		}

		// SAE J2534-1:2004 7.3.3
		void checkBattery(EntryReport& entry, uint32_t millivolts)
		{
			const string value = "The device reports " + to_string(millivolts) + " mV on pin 16 of the vehicle connector";
			if (millivolts == 0)
				entry.findings.push_back(
					{Severity::NOTE, "vbatt-none", value + ": it is not connected to a vehicle, or the vehicle supplies no voltage there.", ""});
			else if (j2534::reportsVolts(millivolts))
				entry.findings.push_back(
					{Severity::ERROR, "vbatt-units",
					 value + ". A value in millivolts rounded to a tenth of a volt is 0 or at least 100, so the driver probably reports volts.",
					 "Update the driver. Programs that check the battery voltage may refuse to start."});
			else if (!j2534::isRoundedToTenth(millivolts))
				entry.findings.push_back(
					{Severity::NOTE, "vbatt-not-rounded", value + ", which is not rounded to a tenth of a volt as the standard asks.", ""});
		}

		void checkCalls(EntryReport& entry, const DeviceReport& device)
		{
			for (const CallResult& call : device.calls) {
				if (call.code == j2534::statusNoerror)
					continue;
				if (call.function == "PassThruOpen")
					checkOpen(entry, call);
				else
					entry.findings.push_back({Severity::WARNING, "call-failed", failure(call), updateDriver});
			}
			if (device.apiVersion && *device.apiVersion != j2534::apiVersion0404)
				entry.findings.push_back(
					{Severity::WARNING, "api-version-mismatch",
					 "The driver reports API version \"" + printable(*device.apiVersion) + "\", but it is registered as an API 04.04 driver.",
					 "Install a driver from the vendor that implements API 04.04."});
			if (device.batteryMillivolts)
				checkBattery(entry, *device.batteryMillivolts);
		}

		void checkEnding(EntryReport& entry, const DeviceReport& device, bool isFinished, uint32_t timeoutMs)
		{
			string step = device.step.empty() ? "loading" : device.step;
			if (isFinished)
				step = "unloading";
			if (device.outcome == DeviceOutcome::TIMED_OUT)
				entry.findings.push_back(
					{Severity::ERROR, "driver-hung", "The driver did not return from " + step + " within " + to_string(timeoutMs / 1000) + " seconds.",
					 "Unplug the device, plug it in again and close other programs that use it. If it happens again, update the driver."});
			else if (device.outcome == DeviceOutcome::CRASHED)
				entry.findings.push_back({isFinished ? Severity::WARNING : Severity::ERROR, "driver-crashed",
										  "The driver crashed in " + step + " (exception " + hex32(device.detail) +
											  "). It ran in a separate process, so nothing else was affected.",
										  updateDriver});
			else if (device.outcome == DeviceOutcome::ENDED)
				entry.findings.push_back({Severity::ERROR, "driver-ended",
										  "The driver ended the check during " + step + " (exit code " + to_string(device.detail) + ").", updateDriver});
		}
	}

	void checkDevice(EntryReport& entry, const probe::RunOutcome& run, uint32_t timeoutMs)
	{
		DeviceReport device;
		if (!run) {
			device.outcome = DeviceOutcome::START_FAILED;
			device.detail = run.error();
			entry.findings.push_back({Severity::ERROR, "helper-failed",
									  "PassThru Doctor could not start its helper for this driver (Windows error " + to_string(run.error()) + ").",
									  "Keep passthru-doctor.exe and passthru-doctor-x86.exe together in one folder."});
			entry.device = std::move(device);
			return;
		}
		device.detail = run->exitCode;
		const auto parsed = probe::parseOutput(run->output);
		if (!parsed) {
			device.outcome = DeviceOutcome::UNREADABLE;
			entry.findings.push_back({Severity::ERROR, "helper-output",
									  "Line " + to_string(parsed.error()) + " of the device check is output that PassThru Doctor cannot read.",
									  "Run the check again. If it happens again, report it to the PassThru Doctor project."});
			entry.device = std::move(device);
			return;
		}
		device.step = parsed->pending;
		device.calls = parsed->calls;
		device.firmwareVersion = parsed->firmwareVersion;
		device.libraryVersion = parsed->libraryVersion;
		device.apiVersion = parsed->apiVersion;
		device.batteryMillivolts = parsed->batteryMillivolts;
		if (run->hasTimedOut)
			device.outcome = DeviceOutcome::TIMED_OUT;
		else if (run->exitCode >= exceptionCodes)
			device.outcome = DeviceOutcome::CRASHED;
		else if (!parsed->isFinished || run->exitCode != 0)
			device.outcome = DeviceOutcome::ENDED;
		else if (parsed->loadError || !parsed->missingFunctions.empty())
			device.outcome = DeviceOutcome::NOT_STARTED;
		if (parsed->loadError)
			entry.findings.push_back({Severity::ERROR, "library-load-failed", loadProblem(*parsed->loadError),
									  "Reinstall the driver. A missing runtime of the vendor, such as a Visual C++ runtime, also causes this."});
		checkCalls(entry, device);
		checkEnding(entry, device, parsed->isFinished, timeoutMs);
		entry.device = std::move(device);
	}
}
