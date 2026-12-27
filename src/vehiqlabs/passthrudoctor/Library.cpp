#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		const string reinstallDriver = "Reinstall the driver of the device from its vendor, or remove the registration with the vendor's uninstaller.";
		const string vendorSite = "Reinstall the driver from the vendor's own website. If the problem remains, ask the vendor.";

		void reportFile(EntryReport& entry, const string& shown, const FileError& error)
		{
			if (error.problem == FileProblem::MISSING)
				entry.findings.push_back({Severity::ERROR, "library-not-found", "The driver DLL " + shown + " does not exist.", reinstallDriver});
			else if (error.problem == FileProblem::UNREADABLE)
				entry.findings.push_back({Severity::ERROR, "library-unreadable",
										  "The driver DLL " + shown + " cannot be read (Windows error " + to_string(error.code) + ").", reinstallDriver});
			else
				entry.findings.push_back({Severity::WARNING, "library-too-large",
										  "The driver DLL " + shown + " is larger than 256 MiB, so PassThru Doctor did not inspect it.", ""});
		}

		void reportFormat(EntryReport& entry, const string& shown, PeError error)
		{
			if (error == PeError::NOT_PE)
				entry.findings.push_back({Severity::ERROR, "library-not-dll", shown + " is not a Windows DLL.", reinstallDriver});
			else if (error == PeError::DAMAGED)
				entry.findings.push_back(
					{Severity::ERROR, "library-damaged", "The headers of the driver DLL " + shown + " are damaged.", reinstallDriver});
			else
				entry.findings.push_back(
					{Severity::ERROR, "library-bad-exports", "The export table of the driver DLL " + shown + " is damaged.", reinstallDriver});
		}

		optional<PeImage> readImage(EntryReport& entry, LibraryReport& library, const OsInfo& os, const Win32Api& api)
		{
			const string shown = utf8(library.path);
			const auto file = readFile(api, os.FilePath(entry.source.view, library.path), librarySizeLimit);
			if (!file) {
				library.fileError = file.error();
				reportFile(entry, shown, file.error());
				return nullopt;
			}
			const auto image = parsePe(*file);
			if (!image) {
				library.formatError = image.error();
				reportFormat(entry, shown, image.error());
				return nullopt;
			}
			library.machine = image->machine;
			if (!image->isDll) {
				entry.findings.push_back({Severity::ERROR, "library-not-dll", shown + " is a program, not a DLL.", reinstallDriver});
				return nullopt;
			}
			return *image;
		}

		void checkMachine(EntryReport& entry, const LibraryReport& library, const OsInfo& os)
		{
			if (os.ViewAccepts(entry.source.view, library.machine))
				return;
			const bool isFor32Bit = entry.source.view == RegistryView::BITS_32;
			const string fix = isFor32Bit
								   ? "Install the vendor's 32-bit driver for 32-bit programs, or remove this registration with the vendor's uninstaller."
								   : "Install the vendor's 64-bit driver, or use the 32-bit version of your program.";
			entry.findings.push_back({Severity::ERROR, "library-wrong-machine",
									  "The driver DLL is built for " + machineName(library.machine) + ", but it is registered for " +
										  string(viewName(entry.source.view)) + " programs on " + machineName(os.nativeMachine) +
										  " Windows, which cannot load it.",
									  fix});
		}

		// SAE J2534:2002 9.2.2.1
		// SAE J2534-1:2004 9.2.2.1
		void checkExports(EntryReport& entry, LibraryReport& library, const PeImage& image)
		{
			vector<string> decorated;
			for (const string_view name : j2534::requiredExports(entry.source.api)) {
				if (ranges::find(image.exports, name) != image.exports.end())
					continue;
				library.missingExports.emplace_back(name);
				const string prefix = "_" + string(name) + "@";
				if (ranges::any_of(image.exports, [&prefix](const string& exported) { return exported.starts_with(prefix); }))
					decorated.emplace_back(name);
			}
			if (!decorated.empty())
				entry.findings.push_back({Severity::ERROR, "exports-decorated",
										  "The driver DLL exports " + joinList(decorated) +
											  " only with compiler decorations (such as _PassThruOpen@8), so programs cannot find them by name.",
										  "Ask the vendor for a driver built with the export names the standard gives."});
			else if (!library.missingExports.empty())
				entry.findings.push_back({Severity::ERROR, "exports-missing", "The driver DLL does not export " + joinList(library.missingExports) + ".",
										  "Programs cannot use this driver. Install a driver from the vendor that implements API " +
											  string(j2534::apiName(entry.source.api)) + "."});
		}

		void checkSignature(EntryReport& entry, LibraryReport& library, const OsInfo& os, const SignatureVerifier& verifier, bool hasCertificate)
		{
			library.isSignatureChecked = true;
			library.signedBy = verifier.Verify(os.FilePath(entry.source.view, library.path));
			if (library.signedBy.status != SignatureStatus::UNSIGNED_FILE)
				library.signatureKind = hasCertificate ? SignatureKind::EMBEDDED : SignatureKind::CATALOG;
			const Signature& found = library.signedBy;
			if (found.status == SignatureStatus::UNSIGNED_FILE)
				entry.findings.push_back({Severity::WARNING, "library-unsigned",
										  "The driver DLL has no digital signature, so nobody can tell whether it is the vendor's original file.",
										  "Download the driver from the vendor's own website. If the vendor ships it unsigned, ask them to sign it."});
			else if (found.status == SignatureStatus::BAD_DIGEST)
				entry.findings.push_back(
					{Severity::ERROR, "signature-broken",
					 "The digital signature of the driver DLL does not match its contents: the file was changed after it was signed, or it is damaged.",
					 "Reinstall the driver from the vendor's own website and scan the PC for malware."});
			else if (found.status == SignatureStatus::UNTRUSTED)
				entry.findings.push_back({Severity::WARNING, "signature-untrusted",
										  "The driver DLL is signed, but Windows does not trust the signature (" + hex32(found.code) + ").", vendorSite});
		}
	}

	void inspectLibrary(EntryReport& entry, const OsInfo& os, const Win32Api& api, const SignatureVerifier& verifier)
	{
		if (entry.libraryValue.empty())
			return;
		const RegistryValue* const value = findValue(entry.source.values, j2534::libraryValue);
		const bool isExpandable = value->type == REG_EXPAND_SZ;
		const wstring path = isExpandable ? os.Expand(api, entry.source.view, entry.libraryValue) : entry.libraryValue;
		if (isExpandable)
			entry.findings.push_back({Severity::WARNING, "library-expandable",
									  "FunctionLibrary is stored as an expandable string, which some programs do not expand.", vendorSite});
		if (!isCompletePath(path)) {
			entry.findings.push_back({Severity::WARNING, "library-relative-path",
									  "FunctionLibrary does not hold a complete path, so each program loads whichever DLL of that name it finds first.",
									  reinstallDriver});
			return;
		}
		if (os.IsHiddenFrom(entry.source.view, path)) {
			entry.findings.push_back({Severity::ERROR, "library-sysnative",
									  "FunctionLibrary names the driver DLL " + utf8(path) +
										  " through the folder Sysnative, which only 32-bit programs see, so 64-bit programs cannot load it.",
									  reinstallDriver});
			return;
		}
		LibraryReport library;
		library.path = path;
		const auto image = readImage(entry, library, os, api);
		if (image) {
			checkMachine(entry, library, os);
			checkExports(entry, library, *image);
			checkSignature(entry, library, os, verifier, image->hasCertificate);
		}
		entry.library = std::move(library);
	}
}
