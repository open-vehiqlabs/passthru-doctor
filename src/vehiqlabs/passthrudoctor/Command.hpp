#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <span>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	[[nodiscard]] bool restrictLibrarySearch(const Win32Api& api);
	[[nodiscard]] int runCommand(const Win32Api& api, std::span<const std::wstring_view> arguments, HANDLE output);
}
