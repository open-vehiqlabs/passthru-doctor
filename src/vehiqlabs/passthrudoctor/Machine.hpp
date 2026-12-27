#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	enum class RegistryView : std::uint8_t {
		BITS_64,
		BITS_32,
	};

	struct OsInfo final {
		std::uint16_t nativeMachine = 0;
		bool isWow64Process = false;
		std::wstring windowsDirectory;

		[[nodiscard]] bool Is64Bit() const;
		[[nodiscard]] bool ViewAccepts(RegistryView view, std::uint16_t machine) const;
		[[nodiscard]] bool IsOwnView(RegistryView view) const;
		[[nodiscard]] std::wstring Expand(const Win32Api& api, RegistryView view, std::wstring_view text) const;
		[[nodiscard]] std::wstring FilePath(RegistryView view, std::wstring_view path) const;
		[[nodiscard]] bool IsHiddenFrom(RegistryView view, std::wstring_view path) const;
	};

	[[nodiscard]] std::expected<OsInfo, DWORD> queryOs(const Win32Api& api);
	[[nodiscard]] std::string machineName(std::uint16_t machine);
	[[nodiscard]] std::string_view viewName(RegistryView view);
	[[nodiscard]] std::wstring_view helperName(std::uint16_t machine);
}
