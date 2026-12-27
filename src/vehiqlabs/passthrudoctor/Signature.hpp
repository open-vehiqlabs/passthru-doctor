#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	enum class SignatureStatus : std::uint8_t {
		VALID,
		UNSIGNED_FILE,
		BAD_DIGEST,
		UNTRUSTED,
	};

	enum class SignatureKind : std::uint8_t {
		NONE,
		EMBEDDED,
		CATALOG,
	};

	struct Signature final {
		SignatureStatus status = SignatureStatus::UNSIGNED_FILE;
		std::wstring signer;
		std::uint32_t code = 0;
	};

	class SignatureVerifier {
	public:
		SignatureVerifier() = default;
		SignatureVerifier(const SignatureVerifier&) = delete;
		SignatureVerifier& operator=(const SignatureVerifier&) = delete;
		SignatureVerifier(SignatureVerifier&&) = delete;
		SignatureVerifier& operator=(SignatureVerifier&&) = delete;
		virtual ~SignatureVerifier() = default;

		[[nodiscard]] virtual Signature Verify(std::wstring_view path) const = 0;
	};

	class WinSignatureVerifier final : public SignatureVerifier {
	public:
		explicit WinSignatureVerifier(const Win32Api& api) : _api(&api)
		{
		}

		[[nodiscard]] Signature Verify(std::wstring_view path) const override;

	private:
		const Win32Api* _api;
	};
}
