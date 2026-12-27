#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/PeImage.hpp"
#include "vehiqlabs/passthrudoctor/Signature.hpp"

#include <span>
#include <string>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		LONG WINAPI untrustedRoot(HWND, GUID*, LPVOID data)
		{
			return static_cast<WINTRUST_DATA*>(data)->dwStateAction == WTD_STATEACTION_VERIFY ? CERT_E_UNTRUSTEDROOT : ERROR_SUCCESS;
		}

		LONG WINAPI catalogOnly(HWND window, GUID* action, LPVOID data)
		{
			const auto* const trust = static_cast<WINTRUST_DATA*>(data);
			if (trust->dwUnionChoice == WTD_CHOICE_FILE && trust->dwStateAction == WTD_STATEACTION_VERIFY)
				return TRUST_E_NOSIGNATURE;
			return WinVerifyTrust(window, action, data);
		}

		LONG WINAPI unknownProvider(HWND, GUID*, LPVOID data)
		{
			return static_cast<WINTRUST_DATA*>(data)->dwStateAction == WTD_STATEACTION_VERIFY ? TRUST_E_PROVIDER_UNKNOWN : ERROR_SUCCESS;
		}

		DWORD WINAPI nameless(PCCERT_CONTEXT, DWORD, DWORD, void*, LPWSTR, DWORD)
		{
			return 0;
		}

		CRYPT_PROVIDER_DATA* WINAPI noProvider(HANDLE)
		{
			return nullptr;
		}

		CRYPT_PROVIDER_SGNR* WINAPI noSigner(CRYPT_PROVIDER_DATA*, DWORD, BOOL, DWORD)
		{
			return nullptr;
		}

		CRYPT_PROVIDER_SGNR* WINAPI chainlessSigner(CRYPT_PROVIDER_DATA*, DWORD, BOOL, DWORD)
		{
			static CRYPT_PROVIDER_SGNR signer{};
			return &signer;
		}

		BOOL WINAPI noCatalogAdmin(HCATADMIN*, const GUID*, PCWSTR, PCCERT_STRONG_SIGN_PARA, DWORD)
		{
			return FALSE;
		}

		BOOL WINAPI noHash(HCATADMIN, HANDLE, DWORD* size, BYTE*, DWORD)
		{
			*size = 0;
			return FALSE;
		}

		BOOL WINAPI failingHash(HCATADMIN, HANDLE, DWORD* size, BYTE*, DWORD)
		{
			*size = 32;
			return FALSE;
		}

		BOOL WINAPI noCatalogInfo(HCATINFO, CATALOG_INFO*, DWORD)
		{
			return FALSE;
		}

		HANDLE WINAPI noFile(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
		{
			return INVALID_HANDLE_VALUE;
		}

		wstring embeddedSignedProgram()
		{
			const wstring folder = realOs().windowsDirectory + LR"(\System32\)";
			WIN32_FIND_DATAW found{};
			const HANDLE search = FindFirstFileW((folder + L"*.exe").c_str(), &found);
			wstring result;
			for (BOOL more = search != INVALID_HANDLE_VALUE; more != FALSE && result.empty(); more = FindNextFileW(search, &found)) {
				const wstring path = folder + found.cFileName;
				const auto file = readFile(systemApi(), path, librarySizeLimit);
				const auto image = file ? parsePe(*file) : unexpected{PeError::NOT_PE};
				if (image && image->hasCertificate && WinSignatureVerifier(systemApi()).Verify(path).status == SignatureStatus::VALID)
					result = path;
			}
			FindClose(search);
			return result;
		}

		const Test verifiesRealFiles{"signature: verifies embedded and catalog signatures", [] {
										 const WinSignatureVerifier verifier(systemApi());
										 const Signature unsignedDll = verifier.Verify(fake(L"ok"));
										 expect(unsignedDll.status == SignatureStatus::UNSIGNED_FILE && unsignedDll.signer.empty());
										 const Signature system = verifier.Verify(realOs().windowsDirectory + LR"(\System32\kernel32.dll)");
										 expect(system.status == SignatureStatus::VALID && !system.signer.empty());
										 Win32Api api;
										 api.verifyTrust = &catalogOnly;
										 const Signature catalog =
											 WinSignatureVerifier(api).Verify(realOs().windowsDirectory + LR"(\System32\kernel32.dll)");
										 expect(catalog.status == SignatureStatus::VALID && !catalog.signer.empty());
										 const wstring program = embeddedSignedProgram();
										 expect(!program.empty());
										 const Signature embedded = verifier.Verify(program);
										 expect(embedded.status == SignatureStatus::VALID && !embedded.signer.empty());
										 vector<std::byte> copy = readFile(systemApi(), program, librarySizeLimit).value_or(vector<std::byte>(0x401));
										 copy.at(0x400) ^= std::byte{0xFF};
										 writeBytes(scratchFile(L"changed.exe"), copy);
										 expect(verifier.Verify(scratchFile(L"changed.exe")).status == SignatureStatus::BAD_DIGEST);
									 }};

		const Test reportsUntrusted{"signature: reports signatures Windows does not trust", [] {
										Win32Api api;
										api.verifyTrust = &untrustedRoot;
										api.providerData = &noProvider;
										const Signature found = WinSignatureVerifier(api).Verify(fake(L"ok"));
										expect(found.status == SignatureStatus::UNTRUSTED && found.code == static_cast<uint32_t>(CERT_E_UNTRUSTEDROOT) &&
											   found.signer.empty());
										api.verifyTrust = &unknownProvider;
										expect(WinSignatureVerifier(api).Verify(fake(L"ok")).status == SignatureStatus::UNSIGNED_FILE);
										const wstring text = scratchFile(L"text.dll");
										const string words = "not a driver";
										writeBytes(text, as_bytes(span(words)));
										expect(WinSignatureVerifier(systemApi()).Verify(text).status == SignatureStatus::UNSIGNED_FILE);
										api = Win32Api{};
										api.certificateName = &nameless;
										expect(WinSignatureVerifier(api).Verify(realOs().windowsDirectory + LR"(\System32\kernel32.dll)").signer.empty());
										api = Win32Api{};
										api.providerSigner = &noSigner;
										expect(WinSignatureVerifier(api).Verify(realOs().windowsDirectory + LR"(\System32\kernel32.dll)").signer.empty());
										api.providerSigner = &chainlessSigner;
										expect(WinSignatureVerifier(api).Verify(realOs().windowsDirectory + LR"(\System32\kernel32.dll)").signer.empty());
									}};

		const Test survivesCatalogFailures{"signature: treats failing catalog lookups as unsigned", [] {
											   const wstring kernel = realOs().windowsDirectory + LR"(\System32\kernel32.dll)";
											   Win32Api api;
											   api.verifyTrust = &catalogOnly;
											   api.catalogAcquire = &noCatalogAdmin;
											   expect(WinSignatureVerifier(api).Verify(kernel).status == SignatureStatus::UNSIGNED_FILE);
											   api = Win32Api{};
											   api.verifyTrust = &catalogOnly;
											   api.catalogHash = &noHash;
											   expect(WinSignatureVerifier(api).Verify(kernel).status == SignatureStatus::UNSIGNED_FILE);
											   api.catalogHash = &failingHash;
											   expect(WinSignatureVerifier(api).Verify(kernel).status == SignatureStatus::UNSIGNED_FILE);
											   api = Win32Api{};
											   api.verifyTrust = &catalogOnly;
											   api.catalogInfo = &noCatalogInfo;
											   expect(WinSignatureVerifier(api).Verify(kernel).status == SignatureStatus::UNSIGNED_FILE);
											   api = Win32Api{};
											   api.verifyTrust = &catalogOnly;
											   api.createFile = &noFile;
											   expect(WinSignatureVerifier(api).Verify(kernel).status == SignatureStatus::UNSIGNED_FILE);
										   }};
	}
}
