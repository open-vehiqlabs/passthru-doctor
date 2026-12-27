#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		EntryReport entry(wstring_view key, uint16_t machine, RegistryView view, optional<PeError> formatError = nullopt)
		{
			EntryReport out;
			out.source = device(key, LR"(C:\Acme\acme.dll)", view);
			out.library = LibraryReport{};
			out.library->path = LR"(C:\Acme\acme.dll)";
			out.library->formatError = formatError;
			out.library->machine = machine;
			return out;
		}

		Report checked(wstring_view path, vector<EntryReport> entries, OsInfo os = x64Os())
		{
			Report out;
			out.os = std::move(os);
			out.entries = std::move(entries);
			checkProgram(out, path, systemApi());
			return out;
		}

		vector<EntryReport> installed()
		{
			vector<EntryReport> entries = {entry(L"Acme - One", IMAGE_FILE_MACHINE_AMD64, RegistryView::BITS_64),
										   entry(L"Acme - One", IMAGE_FILE_MACHINE_I386, RegistryView::BITS_32),
										   entry(L"Old - Two", IMAGE_FILE_MACHINE_I386, RegistryView::BITS_32),
										   entry(L"Broken - Three", IMAGE_FILE_MACHINE_AMD64, RegistryView::BITS_64, PeError::DAMAGED),
										   entry(L"Wrong - Four", IMAGE_FILE_MACHINE_I386, RegistryView::BITS_64)};
			entries.push_back(entry(L"Acme - One", IMAGE_FILE_MACHINE_AMD64, RegistryView::BITS_64));
			entries.back().source.api = j2534::ApiVersion::V0202;
			entries.push_back(entry(L"Partial - Five", IMAGE_FILE_MACHINE_AMD64, RegistryView::BITS_64));
			entries.back().library->missingExports = {"PassThruOpen"};
			entries.push_back(entry(L"None - Six", 0, RegistryView::BITS_64));
			entries.back().library.reset();
			return entries;
		}

		const Test checks64BitProgram{
			"program: tells which devices a 64-bit program can use", [] {
				const Report result = checked(written(L"oem64.exe", peSpec(IMAGE_FILE_MACHINE_AMD64, false)), installed());
				expect(result.program && result.program->view == RegistryView::BITS_64 && result.program->usable == vector<wstring>{L"Acme - One"});
				expect(!has(result.entries[1].findings, "program-cannot-see") && has(result.entries[2].findings, "program-cannot-see"));
				expect(contains(result.entries[2].findings[0].fix, "64-bit driver") && result.findings.empty());
			}};

		const Test checks32BitPrograms{"program: tells which devices a 32-bit or .NET program can use", [] {
										   const Report x86 = checked(written(L"oem32.exe", peSpec(IMAGE_FILE_MACHINE_I386, false)), installed());
										   expect(x86.program->usable == vector<wstring>{L"Acme - One", L"Old - Two"});
										   expect(contains(x86.entries[3].findings[0].fix, "32-bit driver"));
										   const PeSpec anyCpu = peSpec(IMAGE_FILE_MACHINE_I386, false, {}, 1);
										   expect(checked(written(L"anycpu.exe", anyCpu), installed()).program->view == RegistryView::BITS_64);
										   const PeSpec prefers32 = peSpec(IMAGE_FILE_MACHINE_I386, false, {}, 3);
										   expect(checked(written(L"prefer32.exe", prefers32), installed()).program->view == RegistryView::BITS_32);
										   const OsInfo x86Os{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
										   expect(checked(written(L"anycpu.exe", anyCpu), {}, x86Os).program->machine == IMAGE_FILE_MACHINE_I386);
									   }};

		const Test reportsPrograms{
			"program: reports programs it cannot use or that cannot run", [] {
				const Report none = checked(written(L"oem64.exe", peSpec(IMAGE_FILE_MACHINE_AMD64, false)), {});
				expect(has(none.findings, "program-no-device"));
				const OsInfo x86Os{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				expect(has(checked(written(L"oem64.exe", peSpec(IMAGE_FILE_MACHINE_AMD64, false)), {}, x86Os).findings, "program-cannot-run"));
				expect(has(checked(written(L"arm.exe", peSpec(IMAGE_FILE_MACHINE_ARM64, false)), {}).findings, "program-cannot-run"));
				expect(has(checked(scratchFile(L"absent.exe"), {}).findings, "program-unreadable"));
				expect(has(checked(fake(L"ok"), {}).findings, "program-unreadable"));
				const wstring text = scratchFile(L"text.exe");
				const string words = "not a program";
				writeBytes(text, as_bytes(span(words)));
				expect(has(checked(text, {}).findings, "program-unreadable"));
			}};
	}
}
