#include "vehiqlabs/passthrudoctor/Command.hpp"

#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

int wmain(int count, wchar_t** values)
{
	const Win32Api& api = systemApi();
	const vector<wstring_view> arguments(values + 1, values + count);
	return runCommand(api, arguments, api.getStdHandle(STD_OUTPUT_HANDLE));
}
