#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>
#include <array>
#include <charconv>

using namespace std;

namespace vehiqlabs::passthrudoctor::probe {
	namespace {
		constexpr string_view emptyField = "-";
		constexpr size_t mostFields = 4;

		struct Fields final {
			array<string_view, mostFields> items{};
			size_t count = 0;
		};

		Fields split(string_view text)
		{
			Fields out;
			size_t start = 0;
			while (out.count < mostFields && start <= text.size()) {
				const size_t end = min(text.find(' ', start), text.size());
				out.items.at(out.count++) = text.substr(start, end - start);
				start = end + 1;
			}
			if (start <= text.size())
				out.count = mostFields + 1;
			return out;
		}

		optional<uint32_t> number(string_view text)
		{
			uint32_t value = 0;
			const auto [end, error] = from_chars(text.data(), text.data() + text.size(), value);
			if (error != errc{} || end != text.data() + text.size())
				return nullopt;
			return value;
		}

		optional<string> unhex(string_view text)
		{
			if (text == emptyField)
				return string{};
			string out;
			for (size_t index = 0; index + 1 < text.size(); index += 2) {
				unsigned char value = 0;
				const auto [end, error] = from_chars(text.data() + index, text.data() + index + 2, value, 16);
				if (error != errc{} || end != text.data() + index + 2)
					return nullopt;
				out += static_cast<char>(value);
			}
			if (text.empty() || text.size() % 2 != 0)
				return nullopt;
			return out;
		}

		bool applyCall(Trace& result, const Fields& line)
		{
			const auto& item = line.items;
			if (item[0] == callRecord && line.count == 2 && result.pending.empty()) {
				result.pending = item[1];
				return !result.pending.empty();
			}
			const auto code = line.count == 3 ? number(item[2]) : nullopt;
			if (item[0] == returnRecord && code && item[1] == result.pending) {
				result.calls.push_back({result.pending, *code, {}});
				result.pending.clear();
				return true;
			}
			const auto text = line.count == 2 ? unhex(item[1]) : nullopt;
			if (item[0] == lastErrorRecord && text && !result.calls.empty()) {
				result.calls.back().lastError = *text;
				return true;
			}
			return false;
		}

		bool apply(Trace& result, const Fields& line)
		{
			const auto& item = line.items;
			if (item[0] == loadFailedRecord && line.count == 2) {
				result.loadError = number(item[1]);
				return result.loadError.has_value();
			}
			if (item[0] == missingRecord && line.count == 2 && !item[1].empty()) {
				result.missingFunctions.emplace_back(item[1]);
				return true;
			}
			if (item[0] == versionsRecord && line.count == 4) {
				result.firmwareVersion = unhex(item[1]);
				result.libraryVersion = unhex(item[2]);
				result.apiVersion = unhex(item[3]);
				return result.firmwareVersion && result.libraryVersion && result.apiVersion;
			}
			if (item[0] == batteryRecord && line.count == 2) {
				result.batteryMillivolts = number(item[1]);
				return result.batteryMillivolts.has_value();
			}
			if (item[0] == doneRecord && line.count == 1) {
				result.isFinished = true;
				return true;
			}
			return applyCall(result, line);
		}
	}

	string record(string_view tag, string_view first, string_view second, string_view third)
	{
		string out(tag);
		for (const string_view field : {first, second, third})
			if (!field.empty()) {
				out += ' ';
				out += field;
			}
		out += '\n';
		return out;
	}

	string hex(string_view bytes)
	{
		if (bytes.empty())
			return string(emptyField);
		return hexBytes(bytes);
	}

	expected<Trace, size_t> parseOutput(string_view output)
	{
		Trace result;
		size_t line = 1;
		for (size_t start = 0; start < output.size(); ++line) {
			const size_t end = output.find('\n', start);
			if (end == string_view::npos || !apply(result, split(output.substr(start, end - start))))
				return unexpected{line};
			start = end + 1;
		}
		return result;
	}
}
