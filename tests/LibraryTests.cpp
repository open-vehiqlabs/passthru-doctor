#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"

#include <algorithm>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		EntryReport inspected(const Registration& source, const Signature& found = {SignatureStatus::VALID, L"Acme Corp", 0})
		{
			const FixedVerifier verifier(found);
			EntryReport entry = describe(source, x64Os(), systemApi());
			inspectLibrary(entry, x64Os(), systemApi(), verifier);
			return entry;
		}

		const Test acceptsGoodDriver{"library: accepts a good driver", [] {
										 const EntryReport entry = inspected(device(L"Acme - One", fake(L"ok"), nativeView()));
										 expect(entry.findings.empty() && entry.library && entry.library->machine == nativeMachine());
										 expect(entry.library->isSignatureChecked && entry.library->missingExports.empty());
										 const EntryReport longName = inspected(device(L"Acme - Long", fake(L"long-name"), nativeView()));
										 expect(longName.findings.empty() && longName.library && longName.library->missingExports.empty());
									 }};

		const Test reportsFiles{"library: reports missing, unreadable and large files", [] {
									expect(has(inspected(device(L"A", scratchFile(L"absent.dll"))).findings, "library-not-found"));
									expect(has(inspected(device(L"A", config().scratch)).findings, "library-unreadable"));
									const wstring large = scratchFile(L"large.dll");
									{
										const ScopedHandle file(systemApi(),
																CreateFileW(large.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr));
										LARGE_INTEGER size{};
										size.QuadPart = static_cast<LONGLONG>(librarySizeLimit + 1);
										SetFilePointerEx(file.Get(), size, nullptr, FILE_BEGIN);
										SetEndOfFile(file.Get());
									}
									expect(has(inspected(device(L"A", large)).findings, "library-too-large"));
									DeleteFileW(large.c_str());
								}};

		const Test reportsFormats{"library: reports files that are not good DLLs", [] {
									  const wstring text = scratchFile(L"text.dll");
									  const string words = "not a driver";
									  writeBytes(text, as_bytes(span(words)));
									  expect(has(inspected(device(L"A", text)).findings, "library-not-dll"));
									  vector<std::byte> bytes = buildPe(peSpec());
									  bytes[0x58] = std::byte{0};
									  writeBytes(scratchFile(L"damaged.dll"), bytes);
									  expect(has(inspected(device(L"A", scratchFile(L"damaged.dll"))).findings, "library-damaged"));
									  bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									  bytes[0x400 + 34] = std::byte{0x10};
									  writeBytes(scratchFile(L"exports.dll"), bytes);
									  expect(has(inspected(device(L"A", scratchFile(L"exports.dll"))).findings, "library-bad-exports"));
									  const EntryReport program =
										  inspected(device(L"A", written(L"program.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, false, exports0404()))));
									  expect(has(program.findings, "library-not-dll"));
									  expect(program.library.has_value() && !program.library->isSignatureChecked);
								  }};

		const Test reportsMachines{"library: reports a DLL in the wrong registry view", [] {
									   const wstring x86 = written(L"x86.dll", peSpec(IMAGE_FILE_MACHINE_I386, true, exports0404()));
									   const wstring x64 = written(L"x64.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, exports0404()));
									   const EntryReport in64 = inspected(device(L"A", x86));
									   expect(has(in64.findings, "library-wrong-machine") && contains(in64.findings[0].fix, "64-bit driver"));
									   const EntryReport in32 = inspected(device(L"A", x64, RegistryView::BITS_32));
									   expect(has(in32.findings, "library-wrong-machine") && contains(in32.findings[0].fix, "32-bit driver"));
									   expect(inspected(device(L"A", x64)).findings.empty());
								   }};

		// SAE J2534:2002 9.2.2.1
		// SAE J2534-1:2004 9.2.2.1
		const Test reportsExports{
			"library: reports missing and decorated exports", [] {
				const EntryReport partial = inspected(device(L"A", written(L"partial.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruClose"}))));
				expect(has(partial.findings, "exports-missing") && partial.library->missingExports.size() == 13);
				vector<string> names = exports0404();
				names[0] = "_PassThruOpen@8";
				const EntryReport decorated = inspected(device(L"A", written(L"decorated.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, names))));
				expect(has(decorated.findings, "exports-decorated") && !has(decorated.findings, "exports-missing"));
				const auto listed = [](j2534::ApiVersion api) {
					const auto required = j2534::requiredExports(api);
					return vector<string>(required.begin(), required.end());
				};
				expect(listed(j2534::ApiVersion::V0404) == exports0404() && listed(j2534::ApiVersion::V0202) == exports0202());
				Registration old = device(L"A", written(L"old.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, exports0202())));
				old.api = j2534::ApiVersion::V0202;
				expect(!has(inspected(old).findings, "exports-missing") && inspected(old).library->missingExports.empty());
				vector<string> withoutIoctl = exports0202();
				withoutIoctl.pop_back();
				old.values[2] = textValue(L"FunctionLibrary", written(L"old-partial.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, withoutIoctl)));
				const EntryReport partialOld = inspected(old);
				expect(partialOld.library->missingExports == vector<string>{"PassThruIoctl"});
				expect(ranges::any_of(partialOld.findings,
									  [](const Finding& item) { return item.code == "exports-missing" && contains(item.fix, "API 02.02"); }));
			}};

		const Test reportsSignatures{
			"library: reports unsigned, changed and untrusted DLLs", [] {
				const Registration source = device(L"A", written(L"signed.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, exports0404())));
				expect(has(inspected(source, {}).findings, "library-unsigned") && inspected(source, {}).library->signatureKind == SignatureKind::NONE);
				expect(inspected(source).library->signatureKind == SignatureKind::CATALOG);
				const Registration embedded = device(L"A", written(L"embedded.dll", peSpec(IMAGE_FILE_MACHINE_AMD64, true, exports0404(), nullopt, 8)));
				expect(inspected(embedded).library->signatureKind == SignatureKind::EMBEDDED);
				expect(has(inspected(source, {SignatureStatus::BAD_DIGEST, L"", 0}).findings, "signature-broken"));
				expect(has(inspected(source, {SignatureStatus::UNTRUSTED, L"", 0}).findings, "signature-untrusted"));
			}};

		const Test reportsPaths{
			"library: reports expandable and relative paths", [] {
				Registration source = device(L"A", L"%TEMP%\\absent-acme32.dll");
				source.values[2].type = REG_EXPAND_SZ;
				const EntryReport expanded = inspected(source);
				expect(has(expanded.findings, "library-expandable") && expanded.library && !expanded.library->path.starts_with(L'%'));
				const EntryReport relative = inspected(device(L"A", L"acme32.dll"));
				expect(has(relative.findings, "library-relative-path") && !relative.library);
				Registration in32 = device(L"A", LR"(%ProgramFiles%\Acme\absent-acme32.dll)", RegistryView::BITS_32);
				in32.values[2].type = REG_EXPAND_SZ;
				const EntryReport seen32 = inspected(in32);
				expect(seen32.library && seen32.library->path == expandEnvironment(systemApi(), LR"(%ProgramFiles(x86)%\Acme\absent-acme32.dll)"));
				const EntryReport hidden = inspected(device(L"A", LR"(C:\Windows\Sysnative\acme64.dll)"));
				expect(has(hidden.findings, "library-sysnative") && !hidden.library);
				expect(!has(inspected(device(L"A", LR"(C:\Windows\Sysnative\acme32.dll)", RegistryView::BITS_32)).findings, "library-sysnative"));
				Registration empty = device(L"A", L"");
				expect(!inspected(empty).library);
			}};
	}
}
