#pragma once

#include "Standard.hpp"

#include "vehiqlabs/passthrudoctor/Machine.hpp"
#include "vehiqlabs/passthrudoctor/Registry.hpp"
#include "vehiqlabs/passthrudoctor/Report.hpp"
#include "vehiqlabs/passthrudoctor/Signature.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tests {
	using vehiqlabs::passthrudoctor::Finding;
	using vehiqlabs::passthrudoctor::OsInfo;
	using vehiqlabs::passthrudoctor::Registration;
	using vehiqlabs::passthrudoctor::Registry;
	using vehiqlabs::passthrudoctor::RegistryResult;
	using vehiqlabs::passthrudoctor::RegistryValue;
	using vehiqlabs::passthrudoctor::RegistryView;
	using vehiqlabs::passthrudoctor::Signature;
	using vehiqlabs::passthrudoctor::SignatureKind;
	using vehiqlabs::passthrudoctor::SignatureStatus;
	using vehiqlabs::passthrudoctor::SignatureVerifier;

	class FakeRegistry final : public Registry {
	public:
		void AddKey(RegistryView view, std::wstring_view path);
		void Set(RegistryView view, std::wstring_view path, RegistryValue value);
		void SetText(RegistryView view, std::wstring_view path, std::wstring_view name, std::wstring_view text, std::uint32_t type = REG_SZ);
		void SetDword(RegistryView view, std::wstring_view path, std::wstring_view name, std::uint32_t value);
		void MakeUnreadable(RegistryView view, std::wstring_view path);
		void MakeUnlistable(RegistryView view, std::wstring_view path);

		[[nodiscard]] RegistryResult<std::vector<std::wstring>> Subkeys(RegistryView view, std::wstring_view path) const override;
		[[nodiscard]] RegistryResult<std::vector<RegistryValue>> Values(RegistryView view, std::wstring_view path) const override;

	private:
		struct Node final {
			std::wstring name;
			std::vector<RegistryValue> values;
			bool isUnreadable = false;
			bool isUnlistable = false;
		};

		std::map<std::pair<RegistryView, std::wstring>, Node> _keys;
	};

	class FixedVerifier final : public SignatureVerifier {
	public:
		explicit FixedVerifier(Signature result = {SignatureStatus::VALID, L"Acme Corp", 0}) : _result(std::move(result))
		{
		}

		[[nodiscard]] Signature Verify(std::wstring_view) const override
		{
			return _result;
		}

	private:
		Signature _result;
	};

	struct PeSpec final {
		std::uint16_t machine = IMAGE_FILE_MACHINE_AMD64;
		bool isDll = true;
		std::vector<std::string> exports;
		std::optional<std::uint32_t> clrFlags;
		std::uint32_t certificateSize = 0;
	};

	[[nodiscard]] RegistryValue textValue(std::wstring_view name, std::wstring_view text, std::uint32_t type = REG_SZ);
	[[nodiscard]] RegistryValue dwordValue(std::wstring_view name, std::uint32_t value);
	[[nodiscard]] PeSpec peSpec(std::uint16_t machine = IMAGE_FILE_MACHINE_AMD64, bool isDll = true, std::vector<std::string> exports = {},
								std::optional<std::uint32_t> clrFlags = std::nullopt, std::uint32_t certificateSize = 0);
	[[nodiscard]] std::vector<std::byte> buildPe(const PeSpec& spec);
	void writeBytes(std::wstring_view path, std::span<const std::byte> bytes);
	[[nodiscard]] OsInfo x64Os();
	[[nodiscard]] OsInfo realOs();
	[[nodiscard]] std::wstring devicePath(std::wstring_view key);
	[[nodiscard]] RegistryView nativeView();
	[[nodiscard]] RegistryView otherView();
	[[nodiscard]] std::uint16_t nativeMachine();
	[[nodiscard]] bool has(const std::vector<Finding>& findings, std::string_view code);
	[[nodiscard]] std::wstring written(std::wstring_view name, const PeSpec& spec);
	[[nodiscard]] Registration device(std::wstring_view key, std::wstring_view library, RegistryView view = RegistryView::BITS_64);
}
