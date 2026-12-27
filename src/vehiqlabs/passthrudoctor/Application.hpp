#pragma once

#include "vehiqlabs/passthrudoctor/Options.hpp"
#include "vehiqlabs/passthrudoctor/Registry.hpp"
#include "vehiqlabs/passthrudoctor/Signature.hpp"
#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <string>

namespace vehiqlabs::passthrudoctor {
	inline constexpr int exitClean = 0;
	inline constexpr int exitErrors = 1;
	inline constexpr int exitUsage = 2;

	struct Environment final {
		const Win32Api& api;
		const Registry& source;
		const SignatureVerifier& verifier;
		const probe::Prober& deviceProber;
		OsInfo os;
		std::wstring helperDirectory;
	};

	struct CommandOutput final {
		int exitCode = exitClean;
		std::string text;
	};

	[[nodiscard]] CommandOutput runApplication(const Options& chosen, const Environment& context);
}
