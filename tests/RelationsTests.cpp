#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"

#include <algorithm>
#include <utility>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		EntryReport entry(wstring_view key, wstring_view name, wstring_view library, RegistryView view)
		{
			EntryReport out;
			out.source = device(key, library, view);
			out.name = name;
			out.path = key;
			if (!library.empty()) {
				out.library = LibraryReport{};
				out.library->path = library;
			}
			return out;
		}

		Report related(vector<EntryReport> entries, OsInfo os = x64Os())
		{
			Report out;
			out.os = std::move(os);
			out.entries = std::move(entries);
			relate(out);
			return out;
		}

		const Test findsDuplicates{
			"relations: finds duplicate names and one DLL in both views", [] {
				const Report result = related({entry(L"Acme - One", L"Turtle", LR"(C:\Acme\acme.dll)", RegistryView::BITS_64),
											   entry(L"Acme - Two", L"turtle", LR"(C:\Acme\acme.dll)", RegistryView::BITS_64),
											   entry(L"Acme - One", L"Turtle", LR"(C:\Acme\ACME.dll)", RegistryView::BITS_32)});
				expect(has(result.entries[0].findings, "duplicate-name") && has(result.entries[1].findings, "duplicate-name"));
				expect(!has(result.entries[2].findings, "duplicate-name") && has(result.entries[2].findings, "library-in-both-views"));
				expect(has(result.entries[0].findings, "library-in-both-views") && !has(result.entries[0].findings, "only-64-bit-programs"));
				expect(has(result.entries[1].findings, "only-64-bit-programs"));
				const auto shared = [](const EntryReport& item) {
					return ranges::count_if(item.findings, [](const Finding& finding) { return finding.code == "library-in-both-views"; });
				};
				expect(shared(result.entries[0]) == 1 && shared(result.entries[1]) == 1 && shared(result.entries[2]) == 1);
				expect(contains(result.entries[2].findings[0].problem, "for 64-bit programs (Acme - One, Acme - Two)."));
				expect(contains(result.entries[0].findings[1].problem, "for 32-bit programs (Acme - One)."));
			}};

		const Test respectsSystemFolders{
			"relations: accepts System32 paths in both views", [] {
				const Report result = related({entry(L"A", L"", LR"(C:\Windows\System32\acme.dll)", RegistryView::BITS_64),
											   entry(L"A", L"", LR"(C:\Windows\System32\acme.dll)", RegistryView::BITS_32),
											   entry(L"B", L"", L"", RegistryView::BITS_32), entry(L"C", L"", L"", RegistryView::BITS_64)});
				expect(result.entries[0].findings.empty() && result.entries[1].findings.empty());
				expect(has(result.entries[2].findings, "only-32-bit-programs") && has(result.entries[3].findings, "only-64-bit-programs"));
				Registration other = device(L"A", L"", RegistryView::BITS_32);
				other.api = j2534::ApiVersion::V0202;
				EntryReport old;
				old.source = std::move(other);
				const Report mixed = related({entry(L"A", L"", L"", RegistryView::BITS_64), old});
				expect(has(mixed.entries[0].findings, "only-64-bit-programs"));
				Registration serial = device(L"Serial", L"", RegistryView::BITS_64);
				serial.api = j2534::ApiVersion::V0202;
				serial.vendorKey = L"Acme";
				EntryReport first;
				first.source = serial;
				first.name = L"Serial";
				serial.vendorKey = L"Other";
				serial.view = RegistryView::BITS_32;
				EntryReport second;
				second.source = std::move(serial);
				second.name = L"Serial";
				const Report vendors = related({first, second, entry(L"Serial", L"Serial", L"", RegistryView::BITS_64)});
				expect(!has(vendors.entries[0].findings, "duplicate-name") && has(vendors.entries[0].findings, "only-64-bit-programs"));
				const Report onX86 = related({entry(L"B", L"", L"", RegistryView::BITS_32)}, OsInfo{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"});
				expect(onX86.entries[0].findings.empty());
			}};

		const Test summarizes{
			"relations: adds the findings of the whole PC", [] {
				Report empty;
				summarize(empty, Inventory{});
				expect(has(empty.findings, "no-drivers") && count(empty, Severity::ERROR) == 1);
				Inventory found;
				found.registrations.push_back(device(L"A", L""));
				found.api0500 = {{RegistryView::BITS_64, L"New - One"}, {RegistryView::BITS_32, L"New - Two"}};
				found.emptyVendors.push_back({RegistryView::BITS_32, L"Acme"});
				found.unreadableKeys.push_back({RegistryView::BITS_64, wstring(j2534::supportKey0404), ERROR_ACCESS_DENIED});
				Report result;
				summarize(result, found);
				expect(result.api0500.size() == 2 && has(result.findings, "api-0500-not-checked") && has(result.findings, "vendor-without-devices"));
				expect(contains(result.findings[0].problem, "API 05.00: New - One (64-bit), New - Two (32-bit)."));
				Inventory newer;
				newer.api0500 = {{RegistryView::BITS_64, L"New - One"}};
				Report onlyNewer;
				summarize(onlyNewer, newer);
				expect(!has(onlyNewer.findings, "no-drivers") && has(onlyNewer.findings, "api-0500-not-checked"));
				expect(count(result, Severity::WARNING) == 1 && count(result, Severity::NOTE) == 1 && count(result, Severity::ERROR) == 1);
				expect(contains(result.findings[1].problem, "(Windows error 5)"));
			}};
	}
}
