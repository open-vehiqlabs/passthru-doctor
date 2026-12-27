#include "vehiqlabs/passthrudoctor/Render.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		constexpr string_view indent = "  ";
		constexpr size_t labelWidth = 15;

		void field(string& out, string_view label, string_view value)
		{
			if (value.empty())
				return;
			string padded(label);
			padded += ':';
			padded.resize(max(padded.size() + 1, labelWidth), ' ');
			out += string(indent) + padded + string(value) + "\n";
		}

		string signatureText(const LibraryReport& library)
		{
			const Signature& found = library.signedBy;
			if (found.status == SignatureStatus::UNSIGNED_FILE)
				return "none";
			string out = "not trusted";
			if (found.status == SignatureStatus::VALID)
				out = "valid";
			else if (found.status == SignatureStatus::BAD_DIGEST)
				out = "broken";
			out += library.signatureKind == SignatureKind::CATALOG ? " (catalog)" : " (embedded)";
			if (!found.signer.empty())
				out += ", signed by " + utf8(found.signer);
			return out;
		}

		string protocolsText(const EntryReport& entry)
		{
			vector<string> items;
			items.reserve(entry.protocols.size());
			for (const ProtocolCount& protocol : entry.protocols)
				items.push_back(protocol.name + " " + to_string(protocol.channels));
			return joinList(items);
		}

		string deviceText(const EntryReport& entry)
		{
			if (!entry.device)
				return "not run (to run it: --open \"" + utf8(entry.source.key) + "\")";
			const DeviceReport& device = *entry.device;
			string out(outcomeName(device.outcome));
			if (device.firmwareVersion)
				out += ", firmware \"" + printable(*device.firmwareVersion) + R"(", DLL ")" + printable(*device.libraryVersion) + R"(", API ")" +
					   printable(*device.apiVersion) + "\"";
			if (device.batteryMillivolts && !j2534::reportsVolts(*device.batteryMillivolts))
				out += ", battery " + batteryVolts(*device.batteryMillivolts);
			return out;
		}

		void findings(string& out, const vector<Finding>& items, string_view prefix)
		{
			for (const Finding& item : items) {
				string label(severityName(item.level));
				for (char& character : label)
					character = static_cast<char>(character - ('a' - 'A'));
				label.resize(9, ' ');
				out += string(prefix) + label + item.problem + "\n";
				if (!item.fix.empty())
					out += string(prefix) + string(9, ' ') + "Fix: " + item.fix + "\n";
			}
		}

		void entryText(string& out, const EntryReport& entry, size_t number, size_t total)
		{
			out += "\nRegistration " + to_string(number) + " of " + to_string(total) + ": " + utf8(entry.source.key) + "\n";
			field(out, "For", string(viewName(entry.source.view)) + " programs, API " + string(j2534::apiName(entry.source.api)));
			field(out, "Key", utf8(entry.path));
			field(out, "Vendor", utf8(entry.vendor));
			field(out, "Name", utf8(entry.name));
			field(out, "Driver", utf8(entry.libraryValue));
			if (entry.library && entry.library->HasImage())
				field(out, "Built for", machineName(entry.library->machine));
			if (entry.library && entry.library->isSignatureChecked)
				field(out, "Signature", signatureText(*entry.library));
			field(out, "Protocols", protocolsText(entry));
			field(out, "Configuration", utf8(entry.config));
			if (entry.source.api == j2534::ApiVersion::V0404)
				field(out, "Device check", deviceText(entry));
			if (entry.findings.empty())
				out += string(indent) + "No problems found.\n";
			findings(out, entry.findings, indent);
		}
	}

	string renderText(const Report& result)
	{
		string out = string(toolName) + " " + string(toolVersion) + ", " + string(toolTagline) + "\n";
		out += "Windows: " + machineName(result.os.nativeMachine) +
			   (result.os.Is64Bit() ? ", 64-bit and 32-bit registrations\n" : ", 32-bit registrations\n");
		for (size_t index = 0; index < result.entries.size(); ++index)
			entryText(out, result.entries[index], index + 1, result.entries.size());
		if (result.program) {
			vector<string> keys;
			for (const wstring& key : result.program->usable)
				keys.push_back(utf8(key));
			const string usable = joinList(keys);
			out += "\nProgram: " + utf8(result.program->path) + " runs as a " + string(viewName(result.program->view)) + " (" +
				   machineName(result.program->machine) + ") program and can use: " + (usable.empty() ? "no device" : usable) + "\n";
		}
		if (!result.findings.empty()) {
			out += "\nGeneral findings:\n";
			findings(out, result.findings, indent);
		}
		out += "\nSummary: " + to_string(count(result, Severity::ERROR)) + " error(s), " + to_string(count(result, Severity::WARNING)) + " warning(s), " +
			   to_string(count(result, Severity::NOTE)) + " note(s).\n";
		return out;
	}
}
