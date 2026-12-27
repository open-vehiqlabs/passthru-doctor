#include "vehiqlabs/passthrudoctor/Signature.hpp"

#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <vector>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		struct TrustResult final {
			LONG status = 0;
			wstring signer;
		};

		wstring signerOf(const Win32Api& api, HANDLE state)
		{
			CRYPT_PROVIDER_DATA* const data = api.providerData(state);
			const CRYPT_PROVIDER_SGNR* const signer = data == nullptr ? nullptr : api.providerSigner(data, 0, FALSE, 0);
			if (signer == nullptr || signer->csCertChain == 0)
				return {};
			const PCCERT_CONTEXT certificate = signer->pasCertChain[0].pCert;
			const DWORD size = api.certificateName(certificate, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, nullptr, 0);
			wstring name(size, L'\0');
			api.certificateName(certificate, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name.data(), size);
			name.resize(size > 0 ? size - 1 : 0);
			return name;
		}

		TrustResult verifyWith(const Win32Api& api, WINTRUST_DATA& data)
		{
			GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
			data.cbStruct = sizeof(data);
			data.dwUIChoice = WTD_UI_NONE;
			data.fdwRevocationChecks = WTD_REVOKE_NONE;
			data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL | WTD_REVOCATION_CHECK_NONE;
			data.dwStateAction = WTD_STATEACTION_VERIFY;
			const HWND noUser = static_cast<HWND>(INVALID_HANDLE_VALUE);
			TrustResult result;
			result.status = api.verifyTrust(noUser, &action, &data);
			result.signer = signerOf(api, data.hWVTStateData);
			data.dwStateAction = WTD_STATEACTION_CLOSE;
			api.verifyTrust(noUser, &action, &data);
			return result;
		}

		TrustResult verifyEmbedded(const Win32Api& api, const wstring& path)
		{
			WINTRUST_FILE_INFO file{};
			file.cbStruct = sizeof(file);
			file.pcwszFilePath = path.c_str();
			WINTRUST_DATA data{};
			data.dwUnionChoice = WTD_CHOICE_FILE;
			data.pFile = &file;
			return verifyWith(api, data);
		}

		class CatalogSession final {
		public:
			CatalogSession(const Win32Api& api, const wchar_t* algorithm) : _api(&api)
			{
				if (api.catalogAcquire(&_admin, nullptr, algorithm, nullptr, 0) == FALSE)
					_admin = nullptr;
			}
			CatalogSession(const CatalogSession&) = delete;
			CatalogSession& operator=(const CatalogSession&) = delete;
			CatalogSession(CatalogSession&&) = delete;
			CatalogSession& operator=(CatalogSession&&) = delete;
			~CatalogSession()
			{
				if (_info != nullptr)
					_api->catalogReleaseInfo(_admin, _info, 0);
				if (_admin != nullptr)
					_api->catalogRelease(_admin, 0);
			}

			[[nodiscard]] optional<TrustResult> Verify(const wstring& path)
			{
				const ScopedHandle file(*_api, _api->createFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
																FILE_ATTRIBUTE_NORMAL, nullptr));
				DWORD size = 0;
				if (_admin == nullptr || !file.IsValid())
					return nullopt;
				_api->catalogHash(_admin, file.Get(), &size, nullptr, 0);
				vector<BYTE> hash(size);
				if (size == 0 || _api->catalogHash(_admin, file.Get(), &size, hash.data(), 0) == FALSE)
					return nullopt;
				_info = _api->catalogFind(_admin, hash.data(), size, 0, nullptr);
				CATALOG_INFO catalog{};
				catalog.cbStruct = sizeof(catalog);
				if (_info == nullptr || _api->catalogInfo(_info, &catalog, 0) == FALSE)
					return nullopt;
				string digits = hexBytes(string_view(reinterpret_cast<const char*>(hash.data()), hash.size()));
				ranges::transform(digits, digits.begin(), [](char digit) { return static_cast<char>(toupper(static_cast<unsigned char>(digit))); });
				const wstring tag = wide(digits);
				WINTRUST_CATALOG_INFO member{};
				member.cbStruct = sizeof(member);
				member.pcwszCatalogFilePath = catalog.wszCatalogFile;
				member.pcwszMemberTag = tag.c_str();
				member.pcwszMemberFilePath = path.c_str();
				member.hMemberFile = file.Get();
				member.pbCalculatedFileHash = hash.data();
				member.cbCalculatedFileHash = size;
				member.hCatAdmin = _admin;
				WINTRUST_DATA data{};
				data.dwUnionChoice = WTD_CHOICE_CATALOG;
				data.pCatalog = &member;
				return verifyWith(*_api, data);
			}

		private:
			const Win32Api* _api;
			HCATADMIN _admin = nullptr;
			HCATINFO _info = nullptr;
		};

		bool meansUnsigned(LONG status)
		{
			return status == TRUST_E_NOSIGNATURE || status == TRUST_E_SUBJECT_FORM_UNKNOWN || status == TRUST_E_PROVIDER_UNKNOWN;
		}

		Signature classify(const TrustResult& result)
		{
			Signature out;
			out.signer = result.signer;
			out.code = static_cast<uint32_t>(result.status);
			if (result.status == ERROR_SUCCESS)
				out.status = SignatureStatus::VALID;
			else if (meansUnsigned(result.status))
				out.status = SignatureStatus::UNSIGNED_FILE;
			else if (result.status == TRUST_E_BAD_DIGEST)
				out.status = SignatureStatus::BAD_DIGEST;
			else
				out.status = SignatureStatus::UNTRUSTED;
			return out;
		}
	}

	Signature WinSignatureVerifier::Verify(wstring_view path) const
	{
		const wstring name(path);
		const TrustResult embedded = verifyEmbedded(*_api, name);
		if (!meansUnsigned(embedded.status))
			return classify(embedded);
		constexpr array<const wchar_t*, 2> algorithms = {BCRYPT_SHA256_ALGORITHM, nullptr};
		for (const wchar_t* const algorithm : algorithms) {
			CatalogSession session(*_api, algorithm);
			const auto catalog = session.Verify(name);
			if (catalog)
				return classify(*catalog);
		}
		return classify(embedded);
	}
}
