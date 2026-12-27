#include "vehiqlabs/passthrudoctor/JsonWriter.hpp"
#include "vehiqlabs/passthrudoctor/Render.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		void optionalText(JsonWriter& out, string_view key, const optional<string>& value)
		{
			if (value)
				out.Text(key, printable(*value));
			else
				out.Null(key);
		}

		void findings(JsonWriter& out, const vector<Finding>& items)
		{
			out.BeginArray("findings");
			for (const Finding& item : items)
				out.BeginObject()
					.Text("severity", severityName(item.level))
					.Text("code", item.code)
					.Text("problem", item.problem)
					.Text("fix", item.fix)
					.End();
			out.End();
		}

		void library(JsonWriter& out, const LibraryReport& found)
		{
			out.BeginObject("library").Text("path", utf8(found.path));
			out.Text("file", found.fileError ? fileProblemName(found.fileError->problem) : "ok");
			out.Text("format", found.formatError ? peErrorName(*found.formatError) : "ok");
			if (found.HasImage())
				out.Text("machine", machineName(found.machine));
			if (found.isSignatureChecked)
				out.BeginObject("signature")
					.Text("status", signatureStatusName(found.signedBy.status))
					.Text("kind", signatureKindName(found.signatureKind))
					.Text("signer", utf8(found.signedBy.signer))
					.End();
			out.BeginArray("missingExports");
			for (const string& name : found.missingExports)
				out.Text({}, name);
			out.End().End();
		}

		void device(JsonWriter& out, const DeviceReport& found)
		{
			out.BeginObject("deviceCheck")
				.Text("outcome", outcomeName(found.outcome))
				.Text("helper", found.helper)
				.Text("step", found.step)
				.Number("detail", found.detail);
			out.BeginArray("calls");
			for (const CallResult& call : found.calls)
				out.BeginObject()
					.Text("function", call.function)
					.Number("code", call.code)
					.Text("name", j2534::errorName(call.code))
					.Text("lastError", printable(call.lastError))
					.End();
			out.End();
			optionalText(out, "firmwareVersion", found.firmwareVersion);
			optionalText(out, "dllVersion", found.libraryVersion);
			optionalText(out, "apiVersion", found.apiVersion);
			if (found.batteryMillivolts)
				out.Number("batteryMillivolts", *found.batteryMillivolts);
			else
				out.Null("batteryMillivolts");
			out.End();
		}

		void entry(JsonWriter& out, const EntryReport& found)
		{
			out.BeginObject()
				.Text("api", j2534::apiName(found.source.api))
				.Text("view", viewName(found.source.view))
				.Text("key", utf8(found.path))
				.Text("device", utf8(found.source.key))
				.Text("vendor", utf8(found.vendor))
				.Text("name", utf8(found.name))
				.Text("functionLibrary", utf8(found.libraryValue))
				.Text("configApplication", utf8(found.config));
			out.BeginObject("protocols");
			for (const ProtocolCount& protocol : found.protocols)
				out.Number(protocol.name, protocol.channels);
			out.End();
			if (found.library)
				library(out, *found.library);
			else
				out.Null("library");
			if (found.device)
				device(out, *found.device);
			else
				out.Null("deviceCheck");
			findings(out, found.findings);
			out.End();
		}
	}

	string renderJson(const Report& result)
	{
		JsonWriter out;
		out.BeginObject().BeginObject("tool").Text("name", toolName).Text("version", toolVersion).End();
		out.BeginObject("windows").Text("machine", machineName(result.os.nativeMachine)).Boolean("is64Bit", result.os.Is64Bit()).End();
		out.BeginArray("registrations");
		for (const EntryReport& found : result.entries)
			entry(out, found);
		out.End();
		if (result.program) {
			out.BeginObject("program").Text("path", utf8(result.program->path)).Text("machine", machineName(result.program->machine));
			out.Text("view", viewName(result.program->view)).BeginArray("usableDevices");
			for (const wstring& key : result.program->usable)
				out.Text({}, utf8(key));
			out.End().End();
		}
		else
			out.Null("program");
		out.BeginArray("api0500Registrations");
		for (const ListedKey& key : result.api0500)
			out.BeginObject().Text("view", viewName(key.view)).Text("key", utf8(key.key)).End();
		out.End();
		findings(out, result.findings);
		out.BeginObject("summary")
			.Number("errors", count(result, Severity::ERROR))
			.Number("warnings", count(result, Severity::WARNING))
			.Number("notes", count(result, Severity::NOTE))
			.End();
		return out.End().Finish();
	}
}
