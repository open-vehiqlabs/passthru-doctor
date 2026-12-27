#pragma once

#include "vehiqlabs/passthrudoctor/Machine.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	struct RegistryValue final {
		std::wstring name;
		std::uint32_t type = 0;
		std::vector<std::byte> data;
		bool isOversized = false;
	};

	inline constexpr DWORD registrySubkeyLimit = 4096;
	inline constexpr DWORD registryValueCountLimit = 1024;
	inline constexpr DWORD registryValueSizeLimit = 64U * 1024U;
	inline constexpr std::size_t registryKeySizeLimit = 1024U * 1024U;
	inline constexpr LSTATUS registryLimitStatus = ERROR_FILE_TOO_LARGE;

	template <typename Value>
	using RegistryResult = std::expected<Value, LSTATUS>;

	class Registry {
	public:
		Registry() = default;
		Registry(const Registry&) = delete;
		Registry& operator=(const Registry&) = delete;
		Registry(Registry&&) = delete;
		Registry& operator=(Registry&&) = delete;
		virtual ~Registry() = default;

		[[nodiscard]] virtual RegistryResult<std::vector<std::wstring>> Subkeys(RegistryView view, std::wstring_view path) const = 0;
		[[nodiscard]] virtual RegistryResult<std::vector<RegistryValue>> Values(RegistryView view, std::wstring_view path) const = 0;
	};

	class WinRegistry final : public Registry {
	public:
		WinRegistry(const Win32Api& api, HKEY root, bool splitsViews) : _api(&api), _root(root), _splitsViews(splitsViews)
		{
		}

		[[nodiscard]] RegistryResult<std::vector<std::wstring>> Subkeys(RegistryView view, std::wstring_view path) const override;
		[[nodiscard]] RegistryResult<std::vector<RegistryValue>> Values(RegistryView view, std::wstring_view path) const override;

	private:
		const Win32Api* _api;
		HKEY _root;
		bool _splitsViews;
	};
}
