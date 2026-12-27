#include "vehiqlabs/passthrudoctor/Render.hpp"

#include <array>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		template <typename Enum, size_t Size>
		string_view pick(const array<string_view, Size>& names, Enum value)
		{
			return names.at(static_cast<size_t>(value));
		}
	}

	string_view severityName(Severity level)
	{
		return pick(array<string_view, 3>{"error", "warning", "note"}, level);
	}

	string_view signatureStatusName(SignatureStatus status)
	{
		return pick(array<string_view, 4>{"valid", "unsigned", "bad-digest", "untrusted"}, status);
	}

	string_view signatureKindName(SignatureKind kind)
	{
		return pick(array<string_view, 3>{"none", "embedded", "catalog"}, kind);
	}

	string_view outcomeName(DeviceOutcome outcome)
	{
		return pick(array<string_view, 7>{"completed", "not-started", "start-failed", "crashed", "timed-out", "ended", "unreadable"}, outcome);
	}

	string_view fileProblemName(FileProblem problem)
	{
		return pick(array<string_view, 3>{"missing", "unreadable", "too-large"}, problem);
	}

	string_view peErrorName(PeError error)
	{
		return pick(array<string_view, 3>{"not-pe", "damaged", "bad-export-table"}, error);
	}

	string batteryVolts(uint32_t millivolts)
	{
		const uint64_t tenths = (uint64_t{millivolts} + 50) / 100;
		return to_string(tenths / 10) + "." + to_string(tenths % 10) + " V";
	}
}
