#include "vehiqlabs/passthrudoctor/JsonWriter.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <utility>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	void JsonWriter::Open(string_view key)
	{
		if (!_emptyLevels.empty()) {
			_out += _emptyLevels.back() ? "\n" : ",\n";
			_emptyLevels.back() = false;
			_out.append(_emptyLevels.size(), '\t');
		}
		if (!key.empty())
			_out += jsonString(key) + ": ";
	}

	JsonWriter& JsonWriter::BeginObject(string_view key)
	{
		Open(key);
		_out += '{';
		_emptyLevels.push_back(true);
		_closers.push_back('}');
		return *this;
	}

	JsonWriter& JsonWriter::BeginArray(string_view key)
	{
		Open(key);
		_out += '[';
		_emptyLevels.push_back(true);
		_closers.push_back(']');
		return *this;
	}

	JsonWriter& JsonWriter::End()
	{
		const bool empty = _emptyLevels.back();
		_emptyLevels.pop_back();
		if (!empty) {
			_out += '\n';
			_out.append(_emptyLevels.size(), '\t');
		}
		_out += _closers.back();
		_closers.pop_back();
		return *this;
	}

	JsonWriter& JsonWriter::Text(string_view key, string_view value)
	{
		Open(key);
		_out += jsonString(value);
		return *this;
	}

	JsonWriter& JsonWriter::Number(string_view key, uint64_t value)
	{
		Open(key);
		_out += to_string(value);
		return *this;
	}

	JsonWriter& JsonWriter::Boolean(string_view key, bool value)
	{
		Open(key);
		_out += value ? "true" : "false";
		return *this;
	}

	JsonWriter& JsonWriter::Null(string_view key)
	{
		Open(key);
		_out += "null";
		return *this;
	}

	string JsonWriter::Finish()
	{
		_out += '\n';
		return std::move(_out);
	}
}
