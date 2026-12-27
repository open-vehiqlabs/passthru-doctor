#pragma once

#include "vehiqlabs/passthrudoctor/Report.hpp"
#include "vehiqlabs/passthrudoctor/Version.hpp"

#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	inline constexpr std::string_view toolName = "PassThru Doctor";
	inline constexpr std::string_view toolTagline = "for SAE J2534 pass-thru devices";

	[[nodiscard]] std::string_view severityName(Severity level);
	[[nodiscard]] std::string_view signatureStatusName(SignatureStatus status);
	[[nodiscard]] std::string_view signatureKindName(SignatureKind kind);
	[[nodiscard]] std::string_view outcomeName(DeviceOutcome outcome);
	[[nodiscard]] std::string_view fileProblemName(FileProblem problem);
	[[nodiscard]] std::string_view peErrorName(PeError error);
	[[nodiscard]] std::string batteryVolts(std::uint32_t millivolts);

	[[nodiscard]] std::string renderText(const Report& result);
	[[nodiscard]] std::string renderJson(const Report& result);
}
