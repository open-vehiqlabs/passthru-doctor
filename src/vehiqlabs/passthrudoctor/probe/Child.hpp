#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <string_view>

namespace vehiqlabs::passthrudoctor::probe {
	[[nodiscard]] int runChild(const Win32Api& api, std::wstring_view library, HANDLE output);
}
