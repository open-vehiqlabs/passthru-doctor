#include "vehiqlabs/passthrudoctor/Application.hpp"

#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Render.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <array>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		bool loadable(const EntryReport& entry)
		{
			return entry.library && entry.library->HasImage();
		}

		// SAE J2534:2002 7.2
		void checkDeviceOf(EntryReport& entry, const Options& chosen, const Environment& context)
		{
			if (entry.device)
				return;
			const wstring_view helper = loadable(entry) ? helperName(entry.library->machine) : wstring_view{};
			if (entry.source.api == j2534::ApiVersion::V0202)
				entry.findings.push_back(
					{Severity::NOTE, "device-check-0202",
					 "API 02.02 has no PassThruOpen, so a device check would need a connection to the vehicle network, which PassThru Doctor never makes.",
					 ""});
			else if (!loadable(entry))
				entry.findings.push_back(
					{Severity::NOTE, "device-check-skipped", "The device check needs a driver DLL that PassThru Doctor can read.", ""});
			else if (helper.empty())
				entry.findings.push_back(
					{Severity::NOTE, "device-check-no-helper",
					 "PassThru Doctor has no helper for " + machineName(entry.library->machine) + " drivers, so it cannot check this device.", ""});
			if (entry.source.api == j2534::ApiVersion::V0202 || helper.empty())
				return;
			const probe::RunOutcome run =
				context.deviceProber.Run(context.helperDirectory + L"\\" + wstring(helper), entry.library->path, chosen.timeoutMs);
			checkDevice(entry, run, chosen.timeoutMs);
			entry.device->helper = utf8(helper);
		}

		void checkDevices(Report& result, const Options& chosen, const Environment& context)
		{
			for (const wstring& name : chosen.open) {
				bool isFound = false;
				for (EntryReport& entry : result.entries)
					if (sameText(entry.source.key, name)) {
						isFound = true;
						checkDeviceOf(entry, chosen, context);
					}
				if (!isFound)
					result.findings.push_back({Severity::ERROR, "open-unknown-device", "No registration is named \"" + utf8(name) + "\".",
											   "Use --open with a device name exactly as the report shows it."});
			}
			for (EntryReport& entry : result.entries)
				if (chosen.opensAll && entry.source.api == j2534::ApiVersion::V0404)
					checkDeviceOf(entry, chosen, context);
		}
	}

	CommandOutput runApplication(const Options& chosen, const Environment& context)
	{
		if (chosen.wantsHelp || chosen.wantsVersion)
			return {exitClean, chosen.wantsHelp ? usage() : string(toolName) + " " + string(toolVersion) + "\n"};
		constexpr array<RegistryView, 2> both = {RegistryView::BITS_64, RegistryView::BITS_32};
		const span<const RegistryView> views = context.os.Is64Bit() ? span<const RegistryView>(both) : span<const RegistryView>(both).last(1);
		const Inventory found = readInventory(context.source, views);
		Report result;
		result.os = context.os;
		for (const Registration& source : found.registrations) {
			EntryReport entry = describe(source, context.os, context.api);
			inspectLibrary(entry, context.os, context.api, context.verifier);
			result.entries.push_back(std::move(entry));
		}
		relate(result);
		summarize(result, found);
		if (chosen.program)
			checkProgram(result, *chosen.program, context.api);
		checkDevices(result, chosen, context);
		return {count(result, Severity::ERROR) == 0 ? exitClean : exitErrors, chosen.wantsJson ? renderJson(result) : terminalSafe(renderText(result))};
	}
}
