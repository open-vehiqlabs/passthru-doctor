#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor::j2534 {
	enum class ApiVersion : std::uint8_t {
		V0202,
		V0404,
	};

	// SAE J2534:2002 9.2
	inline constexpr std::wstring_view supportKey0202 = L"SOFTWARE\\PassThruSupport";
	inline constexpr std::wstring_view devicesKey = L"Devices";
	inline constexpr std::wstring_view protocolsSupportedValue = L"ProtocolsSupported";
	inline constexpr std::wstring_view deviceIdValue = L"DeviceId";
	inline constexpr std::wstring_view vendorIdValue = L"Id";

	// SAE J2534-1:2004 9.2
	inline constexpr std::wstring_view supportKey0404 = L"SOFTWARE\\PassThruSupport.04.04";
	inline constexpr std::wstring_view vendorValue = L"Vendor";
	inline constexpr std::wstring_view nameValue = L"Name";
	inline constexpr std::wstring_view configValue = L"ConfigApplication";
	inline constexpr std::wstring_view libraryValue = L"FunctionLibrary";

	// SAE J2534-1:2004 9.2
	inline constexpr std::array<std::wstring_view, 10> protocolValues = {
		L"CAN", L"ISO15765", L"J1850PWM", L"J1850VPW", L"ISO9141", L"ISO14230", L"SCI_A_ENGINE", L"SCI_A_TRANS", L"SCI_B_ENGINE", L"SCI_B_TRANS",
	};

	// SAE J2534:2002 9.2.2.1
	inline constexpr std::array<std::string_view, 12> exports0202 = {
		"PassThruConnect",		  "PassThruDisconnect",		  "PassThruReadMsgs",
		"PassThruWriteMsgs",	  "PassThruStartPeriodicMsg", "PassThruStopPeriodicMsg",
		"PassThruStartMsgFilter", "PassThruStopMsgFilter",	  "PassThruSetProgrammingVoltage",
		"PassThruReadVersion",	  "PassThruGetLastError",	  "PassThruIoctl",
	};

	// SAE J2534-1:2004 9.2.2.1
	inline constexpr std::array<std::string_view, 14> exports0404 = {
		"PassThruOpen",
		"PassThruClose",
		"PassThruConnect",
		"PassThruDisconnect",
		"PassThruReadMsgs",
		"PassThruWriteMsgs",
		"PassThruStartPeriodicMsg",
		"PassThruStopPeriodicMsg",
		"PassThruStartMsgFilter",
		"PassThruStopMsgFilter",
		"PassThruSetProgrammingVoltage",
		"PassThruReadVersion",
		"PassThruGetLastError",
		"PassThruIoctl",
	};

	// SAE J2534-1:2004 10
	inline constexpr std::array<std::string_view, 27> errorNames = {
		"STATUS_NOERROR",			"ERR_NOT_SUPPORTED",
		"ERR_INVALID_CHANNEL_ID",	"ERR_INVALID_PROTOCOL_ID",
		"ERR_NULL_PARAMETER",		"ERR_INVALID_IOCTL_VALUE",
		"ERR_INVALID_FLAGS",		"ERR_FAILED",
		"ERR_DEVICE_NOT_CONNECTED", "ERR_TIMEOUT",
		"ERR_INVALID_MSG",			"ERR_INVALID_TIME_INTERVAL",
		"ERR_EXCEEDED_LIMIT",		"ERR_INVALID_MSG_ID",
		"ERR_DEVICE_IN_USE",		"ERR_INVALID_IOCTL_ID",
		"ERR_BUFFER_EMPTY",			"ERR_BUFFER_FULL",
		"ERR_BUFFER_OVERFLOW",		"ERR_PIN_INVALID",
		"ERR_CHANNEL_IN_USE",		"ERR_MSG_PROTOCOL_ID",
		"ERR_INVALID_FILTER_ID",	"ERR_NO_FLOW_CONTROL",
		"ERR_NOT_UNIQUE",			"ERR_INVALID_BAUDRATE",
		"ERR_INVALID_DEVICE_ID",
	};

	inline constexpr std::uint32_t statusNoerror = 0x00;
	inline constexpr std::uint32_t errFailed = 0x07;
	inline constexpr std::uint32_t errDeviceNotConnected = 0x08;
	inline constexpr std::uint32_t errDeviceInUse = 0x0E;

	// SAE J2534-1:2004 7.2.14.3
	inline constexpr std::uint32_t readVbatt = 0x03;

	// SAE J2534-1:2004 7.3.3
	inline constexpr std::uint32_t millivoltsPerTenth = 100;

	// SAE J2534-1:2004 7.2.12
	inline constexpr std::size_t textBufferMinimum = 80;
	inline constexpr std::string_view apiVersion0404 = "04.04";

	inline constexpr std::wstring_view supportKey0500 = L"SOFTWARE\\PassThruSupport.05.00";

	[[nodiscard]] std::span<const std::string_view> requiredExports(ApiVersion api);
	[[nodiscard]] std::string_view apiName(ApiVersion api);
	[[nodiscard]] std::string errorName(std::uint32_t code);
	[[nodiscard]] bool isStandardValue(ApiVersion api, bool isVendorKey, std::wstring_view name);
	[[nodiscard]] bool reportsVolts(std::uint32_t millivolts);
	[[nodiscard]] bool isRoundedToTenth(std::uint32_t millivolts);
}
