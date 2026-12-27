#include "vehiqlabs/passthrudoctor/Text.hpp"

#include "vehiqlabs/passthrudoctor/Windows.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		unsigned byteAt(string_view text, size_t index)
		{
			return index < text.size() ? static_cast<unsigned char>(text[index]) : 0U;
		}

		size_t c1Length(string_view rest)
		{
			return byteAt(rest, 0) == 0xC2U && byteAt(rest, 1) >= 0x80U && byteAt(rest, 1) <= 0x9FU ? 2 : 0;
		}

		size_t unsafeLength(string_view rest)
		{
			const unsigned first = byteAt(rest, 0);
			const unsigned second = byteAt(rest, 1);
			const unsigned third = byteAt(rest, 2);
			if ((first < 0x20U && first != '\n') || first == 0x7FU)
				return 1;
			const bool isEmbedding = second == 0x80U && third >= 0xAAU && third <= 0xAEU;
			const bool isIsolate = second == 0x81U && third >= 0xA6U && third <= 0xA9U;
			return first == 0xE2U && (isEmbedding || isIsolate) ? 3 : c1Length(rest);
		}
	}

	string utf8(wstring_view text)
	{
		const int size = text.empty() ? 0 : WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
		string out(static_cast<size_t>(size), '\0');
		if (size > 0)
			WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
		return out;
	}

	wstring wide(string_view text)
	{
		const int size = text.empty() ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
		wstring out(static_cast<size_t>(size), L'\0');
		if (size > 0)
			MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
		return out;
	}

	string terminalSafe(string_view text)
	{
		string out;
		for (size_t index = 0; index < text.size();) {
			const size_t length = unsafeLength(text.substr(index));
			if (length == 0)
				out += text[index];
			out.append(length, '?');
			index += max<size_t>(length, 1);
		}
		return out;
	}

	string hexBytes(string_view bytes)
	{
		constexpr string_view digits = "0123456789abcdef";
		string out;
		for (const char raw : bytes) {
			const auto value = static_cast<unsigned char>(raw);
			out += digits[value >> 4U];
			out += digits[value & 0x0FU];
		}
		return out;
	}

	string printable(string_view bytes)
	{
		string out;
		for (const char raw : bytes) {
			const auto value = static_cast<unsigned char>(raw);
			if (value >= 0x20U && value < 0x7FU && value != '\\')
				out += raw;
			else
				out += "\\x" + hexBytes(string_view(&raw, 1));
		}
		return out;
	}

	string hex32(uint32_t value)
	{
		const array<char, 4> bytes = {static_cast<char>(value >> 24U), static_cast<char>(value >> 16U), static_cast<char>(value >> 8U),
									  static_cast<char>(value)};
		return "0x" + hexBytes(string_view(bytes.data(), bytes.size()));
	}

	string jsonString(string_view text)
	{
		string out = "\"";
		for (size_t index = 0; index < text.size(); ++index) {
			const char raw = text[index];
			if (raw == '"' || raw == '\\')
				out += string("\\") + raw;
			else if (static_cast<unsigned char>(raw) < 0x20U)
				out += "\\u00" + hexBytes(string_view(&raw, 1));
			else if (c1Length(text.substr(index)) != 0)
				out += "\\u00" + hexBytes(text.substr(++index, 1));
			else
				out += raw;
		}
		out += '"';
		return out;
	}

	string joinList(span<const string> items)
	{
		string out;
		for (const string& item : items)
			out += (out.empty() ? "" : ", ") + item;
		return out;
	}

	bool sameText(wstring_view left, wstring_view right)
	{
		return CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
	}
}
