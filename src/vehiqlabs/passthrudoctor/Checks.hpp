#pragma once

#include "vehiqlabs/passthrudoctor/Report.hpp"
#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor {
	[[nodiscard]] Finding unreadableKey(const std::string& subject, LSTATUS status);
	[[nodiscard]] EntryReport describe(const Registration& source, const OsInfo& os, const Win32Api& api);
	void inspectLibrary(EntryReport& entry, const OsInfo& os, const Win32Api& api, const SignatureVerifier& verifier);
	void relate(Report& result);
	void summarize(Report& result, const Inventory& found);
	void checkProgram(Report& result, std::wstring_view program, const Win32Api& api);
	void checkDevice(EntryReport& entry, const probe::RunOutcome& run, std::uint32_t timeoutMs);
}
