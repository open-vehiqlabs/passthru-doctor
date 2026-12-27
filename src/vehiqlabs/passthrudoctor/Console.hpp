#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <string_view>

namespace vehiqlabs::passthrudoctor {
	[[nodiscard]] bool writeOutput(const Win32Api& api, HANDLE output, std::string_view text);
}
