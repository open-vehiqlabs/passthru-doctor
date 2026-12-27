#include "vehiqlabs/passthrudoctor/j2534/J2534.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>
#include <array>

using namespace std;

namespace vehiqlabs::passthrudoctor::j2534 {
	span<const string_view> requiredExports(ApiVersion api)
	{
		if (api == ApiVersion::V0202)
			return exports0202;
		return exports0404;
	}

	string_view apiName(ApiVersion api)
	{
		return api == ApiVersion::V0202 ? "02.02" : "04.04";
	}

	// SAE J2534-1:2004 10
	string errorName(uint32_t code)
	{
		if (code < errorNames.size())
			return string(errorNames[code]);
		return hex32(code);
	}

	// SAE J2534-1:2004 7.3.3
	bool reportsVolts(uint32_t millivolts)
	{
		return millivolts != 0 && millivolts < millivoltsPerTenth;
	}

	// SAE J2534-1:2004 7.3.3
	bool isRoundedToTenth(uint32_t millivolts)
	{
		return millivolts % millivoltsPerTenth == 0;
	}

	// SAE J2534:2002 9.2
	// SAE J2534-1:2004 9.2
	bool isStandardValue(ApiVersion api, bool isVendorKey, wstring_view name)
	{
		const auto named = [name](span<const wstring_view> names) {
			return ranges::any_of(names, [name](wstring_view known) { return sameText(known, name); });
		};
		constexpr array<wstring_view, 4> device0404 = {vendorValue, nameValue, configValue, libraryValue};
		constexpr array<wstring_view, 5> device0202 = {deviceIdValue, nameValue, protocolsSupportedValue, configValue, libraryValue};
		constexpr array<wstring_view, 2> vendor0202 = {vendorIdValue, nameValue};
		if (api == ApiVersion::V0404)
			return named(device0404) || named(protocolValues);
		return named(isVendorKey ? span<const wstring_view>(vendor0202) : span<const wstring_view>(device0202));
	}
}
