#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Render.hpp"

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		EntryReport sample(SignatureStatus status, SignatureKind kind, wstring signer)
		{
			EntryReport entry;
			entry.source = device(L"Acme - One", LR"(C:\Acme\acme32.dll)", RegistryView::BITS_32);
			entry.path = LR"(HKLM\SOFTWARE\WOW6432Node\PassThruSupport.04.04\Acme - One)";
			entry.vendor = L"Acme Corp";
			entry.name = L"Acme - One";
			entry.libraryValue = LR"(C:\Acme\acme32.dll)";
			entry.config = LR"(C:\Acme\config.exe)";
			entry.protocols = {{"CAN", 2}, {"ISO15765", 1}};
			entry.library = LibraryReport{};
			entry.library->path = LR"(C:\Acme\acme32.dll)";
			entry.library->machine = IMAGE_FILE_MACHINE_I386;
			entry.library->isSignatureChecked = true;
			entry.library->signedBy = {status, std::move(signer), 0};
			entry.library->signatureKind = kind;
			return entry;
		}

		Report sampleReport()
		{
			Report result;
			result.os = x64Os();
			result.entries.push_back(sample(SignatureStatus::VALID, SignatureKind::EMBEDDED, L"Acme Corp"));
			DeviceReport answered;
			answered.helper = "passthru-doctor-x86.exe";
			answered.calls = {{"PassThruOpen", 0, ""}, {"PassThruClose", 8, "gone"}};
			answered.firmwareVersion = "2.1";
			answered.libraryVersion = "1.0";
			answered.apiVersion = "04.04";
			answered.batteryMillivolts = 12650;
			result.entries.back().device = answered;
			result.entries.back().findings.push_back({Severity::WARNING, "call-failed", "PassThruClose failed.", "Update the driver."});
			result.entries.push_back(sample(SignatureStatus::BAD_DIGEST, SignatureKind::CATALOG, L""));
			result.entries.back().device = DeviceReport{};
			result.entries.back().device->outcome = DeviceOutcome::CRASHED;
			result.entries.push_back(sample(SignatureStatus::UNSIGNED_FILE, SignatureKind::NONE, L""));
			result.entries.back().library->formatError = PeError::DAMAGED;
			result.entries.push_back(sample(SignatureStatus::UNTRUSTED, SignatureKind::EMBEDDED, L""));
			result.entries.back().source.api = j2534::ApiVersion::V0202;
			result.entries.push_back(sample(SignatureStatus::VALID, SignatureKind::EMBEDDED, L""));
			result.entries.back().library.reset();
			result.entries.push_back(sample(SignatureStatus::VALID, SignatureKind::EMBEDDED, L""));
			result.entries.back().library->fileError = FileError{FileProblem::MISSING, ERROR_FILE_NOT_FOUND};
			result.entries.back().library->isSignatureChecked = false;
			result.entries.back().library->missingExports = {"PassThruOpen"};
			result.findings.push_back({Severity::NOTE, "api-0500-not-checked", "1 registration(s) for API 05.00 exist.", ""});
			result.program = ProgramReport{LR"(C:\OEM\oem.exe)", IMAGE_FILE_MACHINE_I386, RegistryView::BITS_32, {L"Acme - One", L"Acme - Two"}};
			return result;
		}

		const Test rendersText{
			"render: writes the plain report", [] {
				const string text = renderText(sampleReport());
				expect(contains(text, "PassThru Doctor ") && contains(text, "for SAE J2534 pass-thru devices"));
				expect(contains(text, "Windows: x64, 64-bit and 32-bit registrations") && contains(text, "Registration 1 of 6: Acme - One"));
				expect(contains(text, "  Signature:     valid (embedded), signed by Acme Corp") && contains(text, "broken (catalog)"));
				expect(contains(text, "Signature:     none") && contains(text, "not trusted (embedded)") && contains(text, "Built for:     x86"));
				expect(contains(text, "Protocols:     CAN 2, ISO15765 1") && contains(text, "battery 12.7 V") &&
					   contains(text, "Device check:  crashed\n"));
				expect(contains(text, R"(not run (to run it: --open "Acme - One"))") && contains(text, "  WARNING  PassThruClose failed."));
				expect(contains(text, "           Fix: Update the driver.") && contains(text, "No problems found."));
				expect(contains(text, "can use: Acme - One, Acme - Two") && contains(text, "General findings:\n  NOTE     1 registration"));
				expect(contains(text, "Summary: 0 error(s), 1 warning(s), 1 note(s)."));
				Report small;
				small.os = OsInfo{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				small.program = ProgramReport{LR"(C:\OEM\oem.exe)", IMAGE_FILE_MACHINE_I386, RegistryView::BITS_32, {}};
				const string plain = renderText(small);
				expect(contains(plain, "x86, 32-bit registrations") && contains(plain, "can use: no device") && !contains(plain, "General"));
				Report volts;
				volts.os = x64Os();
				volts.entries.push_back(sample(SignatureStatus::VALID, SignatureKind::EMBEDDED, L""));
				volts.entries.back().device = DeviceReport{};
				volts.entries.back().device->batteryMillivolts = 13;
				expect(!contains(renderText(volts), "battery"));
			}};

		const Test rendersJson{
			"render: writes the JSON report", [] {
				const string json = renderJson(sampleReport());
				expect(json.starts_with("{\n\t\"tool\": {") && json.ends_with("}\n"));
				expect(contains(json, R"("key": "HKLM\\SOFTWARE\\WOW6432Node\\PassThruSupport.04.04\\Acme - One")"));
				expect(contains(json, "\"protocols\": {\n\t\t\t\t\"CAN\": 2,") && contains(json, R"("machine": "x86")"));
				expect(contains(json, R"("status": "bad-digest")") && contains(json, R"("kind": "catalog")") &&
					   contains(json, R"("batteryMillivolts": 12650)"));
				expect(contains(json, R"("name": "ERR_DEVICE_NOT_CONNECTED")") && contains(json, R"("firmwareVersion": null)"));
				expect(contains(json, R"("library": null)") && contains(json, R"("deviceCheck": null)") && contains(json, R"("missingExports": [])"));
				expect(contains(json, "\"usableDevices\": [\n\t\t\t\"Acme - One\",") && contains(json, R"("warnings": 1)"));
				Report small;
				small.os = x64Os();
				const string empty = renderJson(small);
				expect(contains(empty, R"("registrations": [])") && contains(empty, R"("program": null)") && contains(empty, R"("is64Bit": true)"));
				small.os = OsInfo{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				expect(contains(renderJson(small), R"("is64Bit": false)"));
				small.api0500 = {{RegistryView::BITS_32, L"New - One"}};
				expect(contains(renderJson(small), "\"api0500Registrations\": [\n\t\t{\n\t\t\t\"view\": \"32-bit\",\n\t\t\t\"key\": \"New - One\""));
				expect(contains(json, R"("file": "missing")") && contains(json, "\"missingExports\": [\n\t\t\t\t\t\"PassThruOpen\""));
			}};

		const Test namesValues{"render: names every status", [] {
								   expect(severityName(Severity::NOTE) == "note" && signatureStatusName(SignatureStatus::UNTRUSTED) == "untrusted");
								   expect(signatureKindName(SignatureKind::NONE) == "none" && outcomeName(DeviceOutcome::UNREADABLE) == "unreadable");
								   expect(fileProblemName(FileProblem::TOO_LARGE) == "too-large" &&
										  peErrorName(PeError::BAD_EXPORT_TABLE) == "bad-export-table");
								   expect(batteryVolts(0) == "0.0 V" && batteryVolts(12649) == "12.6 V" && batteryVolts(0xFFFFFFFF) == "4294967.3 V");
							   }};
	}
}
