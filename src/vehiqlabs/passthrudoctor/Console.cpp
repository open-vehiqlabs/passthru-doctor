#include "vehiqlabs/passthrudoctor/Console.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <string>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	bool writeOutput(const Win32Api& api, HANDLE output, string_view text)
	{
		DWORD mode = 0;
		DWORD written = 0;
		if (api.getConsoleMode(output, &mode) != FALSE) {
			const wstring characters = wide(text);
			return api.writeConsole(output, characters.data(), static_cast<DWORD>(characters.size()), &written, nullptr) != FALSE;
		}
		return api.writeFile(output, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) != FALSE && written == text.size();
	}
}
