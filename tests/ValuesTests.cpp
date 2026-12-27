#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"

#include <algorithm>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		EntryReport described(const Registration& source)
		{
			return describe(source, x64Os(), systemApi());
		}

		// SAE J2534-1:2004 9.2
		const Test readsCompleteEntry{"values: reads a complete API 04.04 registration", [] {
										  Registration source = device(L"Acme - One", fake(L"ok"));
										  source.values.push_back(dwordValue(L"ISO15765", 2));
										  source.values.push_back(dwordValue(L"J1850PWM", 0));
										  const EntryReport entry = described(source);
										  expect(entry.findings.empty() && entry.vendor == L"Acme Corp" && entry.name == L"Acme - One" &&
												 entry.libraryValue == fake(L"ok"));
										  expect(entry.protocols.size() == 2 && entry.protocols[0].name == "CAN" && entry.protocols[1].channels == 2);
										  expect(entry.path == LR"(HKLM\SOFTWARE\PassThruSupport.04.04\Acme - One)");
									  }};

		const Test reportsMissingValues{
			"values: reports missing and wrong values", [] {
				Registration source;
				source.key = L"Acme - One";
				source.values = {dwordValue(L"Name", 1), textValue(L"CAN", L"2"), textValue(L"ConfigApplication", scratchFile(L"absent.exe"))};
				const EntryReport entry = described(source);
				expect(has(entry.findings, "value-not-text") && has(entry.findings, "value-missing") && has(entry.findings, "protocol-not-number"));
				expect(has(entry.findings, "no-protocols") && has(entry.findings, "config-not-found"));
				expect(entry.findings.front().level == Severity::WARNING && entry.findings.size() == 6);
				source.values = {textValue(L"FunctionLibrary", L"")};
				expect(described(source).findings[3].level == Severity::ERROR);
				source.readStatus = ERROR_ACCESS_DENIED;
				const EntryReport unreadable = described(source);
				expect(unreadable.findings.size() == 1 && has(unreadable.findings, "key-unreadable"));
				source.readStatus = registryLimitStatus;
				const EntryReport large = described(source);
				expect(large.findings.size() == 1 && has(large.findings, "key-too-large") && large.findings[0].problem.contains("more than 4096 subkeys"));
				Registration heavy = device(L"Acme - One", fake(L"ok"));
				for (const size_t index : {size_t{1}, size_t{4}}) {
					heavy.values[index].isOversized = true;
					heavy.values[index].data.clear();
				}
				const EntryReport flagged = described(heavy);
				expect(flagged.findings.size() == 3 && flagged.findings[0].code == "value-too-large" && flagged.findings[1].code == "value-too-large");
				expect(flagged.findings[0].problem.contains("the value Name: it is larger than the 64 KiB") && has(flagged.findings, "no-protocols"));
				expect(flagged.vendor == L"Acme Corp" && flagged.name.empty() && flagged.libraryValue == fake(L"ok"));
				Registration vendorOwn = device(L"Acme - One", fake(L"ok"));
				vendorOwn.values.push_back(RegistryValue{L"AcmeFirmware", REG_BINARY, {}, true});
				const EntryReport noted = described(vendorOwn);
				expect(noted.findings.size() == 1 && noted.findings[0].code == "vendor-value-too-large" && noted.findings[0].level == Severity::NOTE);
				expect(noted.findings[0].fix.empty() && noted.findings[0].problem.contains("the vendor's own value AcmeFirmware"));
			}};

		const Test expandsConfiguration{"values: expands an expandable configuration path", [] {
											Registration source = device(L"Acme - One", fake(L"ok"));
											source.values[3] = textValue(L"ConfigApplication", LR"(%SystemRoot%\System32\cmd.exe)", REG_EXPAND_SZ);
											expect(!has(describe(source, realOs(), systemApi()).findings, "config-not-found"));
											Registration in32 = device(L"Acme - One", fake(L"ok"), RegistryView::BITS_32);
											in32.values[3] = textValue(L"ConfigApplication", LR"(%ProgramFiles%\Acme\absent-setup.exe)", REG_EXPAND_SZ);
											Registration hidden = device(L"Acme - One", fake(L"ok"));
											hidden.values[3] = textValue(L"ConfigApplication", LR"(C:\Windows\Sysnative\cmd.exe)");
											expect(has(describe(hidden, x64Os(), systemApi()).findings, "config-not-found"));
											const EntryReport seen = describe(in32, x64Os(), systemApi());
											expect(ranges::any_of(seen.findings, [](const Finding& item) {
												return item.code == "config-not-found" && item.problem.contains(R"( (x86)\Acme\absent-setup.exe)");
											}));
										}};

		// SAE J2534:2002 9.2
		// SAE J2534-1:2004 9.2
		const Test judgesOversizedValuesByTheStandard{
			"values: warns about oversized values the standard names, and notes the others", [] {
				using j2534::ApiVersion;
				expect(j2534::isStandardValue(ApiVersion::V0404, false, L"functionlibrary"));
				expect(j2534::isStandardValue(ApiVersion::V0404, false, L"ISO15765"));
				expect(!j2534::isStandardValue(ApiVersion::V0404, false, L"AcmeFirmware"));
				expect(j2534::isStandardValue(ApiVersion::V0202, false, L"DeviceId"));
				expect(j2534::isStandardValue(ApiVersion::V0202, false, L"ProtocolsSupported"));
				expect(!j2534::isStandardValue(ApiVersion::V0202, false, L"Id") && !j2534::isStandardValue(ApiVersion::V0202, false, L"CAN"));
				expect(j2534::isStandardValue(ApiVersion::V0202, true, L"Id") && j2534::isStandardValue(ApiVersion::V0202, true, L"Name"));
				expect(!j2534::isStandardValue(ApiVersion::V0202, true, L"DeviceId"));
			}};

		// SAE J2534:2002 9.2
		const Test reads0202Entry{"values: reads an API 02.02 registration", [] {
									  Registration source = device(L"Serial", fake(L"0202"), RegistryView::BITS_32);
									  source.api = j2534::ApiVersion::V0202;
									  source.vendorKey = L"Acme";
									  source.vendorValues = {textValue(L"Name", L"Acme Corp")};
									  source.values.push_back(textValue(L"ProtocolsSupported", L"CAN, ISO15765, CAN , ,J1850VPW,"));
									  const EntryReport entry = described(source);
									  expect(entry.vendor == L"Acme Corp" && has(entry.findings, "api-0202") && entry.findings.size() == 1);
									  expect(entry.protocols.size() == 3 && entry.protocols[0].channels == 2 && entry.protocols[2].name == "J1850VPW");
								  }};
	}
}
