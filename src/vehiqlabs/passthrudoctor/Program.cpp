#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		uint16_t processMachine(const PeImage& image, const OsInfo& os)
		{
			const bool anyCpu = image.machine == IMAGE_FILE_MACHINE_I386 && image.isIlOnly && !image.requires32Bit;
			return anyCpu && os.Is64Bit() ? os.nativeMachine : image.machine;
		}

		bool canRun(uint16_t machine, const OsInfo& os)
		{
			return machine == IMAGE_FILE_MACHINE_I386 || (os.Is64Bit() && os.ViewAccepts(RegistryView::BITS_64, machine));
		}

		bool usable(const EntryReport& entry, const ProgramReport& program)
		{
			const auto& library = entry.library;
			return entry.source.view == program.view && library && library->HasImage() && library->machine == program.machine &&
				   library->missingExports.empty();
		}

		bool listed(const ProgramReport& program, wstring_view key)
		{
			return ranges::any_of(program.usable, [key](const wstring& name) { return sameText(name, key); });
		}

		string described(const ProgramReport& program)
		{
			return utf8(program.path) + " runs as a " + string(viewName(program.view)) + " (" + machineName(program.machine) + ") program";
		}
	}

	void checkProgram(Report& result, wstring_view path, const Win32Api& api)
	{
		const auto file = readFile(api, result.os.FilePath(RegistryView::BITS_64, path), librarySizeLimit);
		const auto parsed = file ? parsePe(*file) : expected<PeImage, PeError>{unexpected{PeError::NOT_PE}};
		if (!parsed || parsed->isDll) {
			result.findings.push_back({Severity::ERROR, "program-unreadable", utf8(path) + " is not a Windows program that PassThru Doctor can read.",
									   "Give the path of the program's .exe file with --for."});
			return;
		}
		ProgramReport program;
		program.path = wstring(path);
		program.machine = processMachine(*parsed, result.os);
		program.view = program.machine == IMAGE_FILE_MACHINE_I386 ? RegistryView::BITS_32 : RegistryView::BITS_64;
		if (!canRun(program.machine, result.os)) {
			result.findings.push_back({Severity::ERROR, "program-cannot-run",
									   utf8(path) + " is built for " + machineName(program.machine) + ", which this " +
										   machineName(result.os.nativeMachine) + " Windows cannot run.",
									   "Use the version of the program that is made for this PC."});
			result.program = std::move(program);
			return;
		}
		for (const EntryReport& entry : result.entries)
			if (usable(entry, program) && !listed(program, entry.source.key))
				program.usable.push_back(entry.source.key);
		for (EntryReport& entry : result.entries)
			if (entry.source.view != program.view && !listed(program, entry.source.key))
				entry.findings.push_back(
					{Severity::WARNING, "program-cannot-see",
					 described(program) + " and cannot see this registration, which is for " + string(viewName(entry.source.view)) + " programs.",
					 program.view == RegistryView::BITS_64 ? "Install the vendor's 64-bit driver, or use the 32-bit version of the program."
														   : "Install the vendor's 32-bit driver, or use the 64-bit version of the program."});
		if (program.usable.empty())
			result.findings.push_back({Severity::ERROR, "program-no-device",
									   described(program) + ", and no pass-thru driver that it can load is registered.",
									   "Install the driver of your device in the version this program needs, as the findings of each registration say."});
		result.program = std::move(program);
	}
}
