#include "Support.hpp"

#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"
#include "vehiqlabs/passthrudoctor/j2534/J2534.hpp"

#include <algorithm>
#include <cwctype>
#include <ranges>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		wstring lower(wstring_view text)
		{
			wstring out(text);
			for (wchar_t& character : out)
				character = static_cast<wchar_t>(towlower(character));
			return out;
		}

		void put(vector<std::byte>& bytes, size_t offset, uint32_t value, size_t width)
		{
			for (size_t index = 0; index < width; ++index)
				bytes[offset + index] = static_cast<std::byte>((value >> (8U * index)) & 0xFFU);
		}
	}

	void FakeRegistry::AddKey(RegistryView view, wstring_view path)
	{
		const wstring original(path);
		for (size_t start = 0;;) {
			const size_t end = original.find(L'\\', start);
			const wstring prefix = original.substr(0, end);
			Node& entry = _keys[{view, lower(prefix)}];
			if (entry.name.empty())
				entry.name = prefix.substr(prefix.rfind(L'\\') + 1);
			if (end == wstring::npos)
				return;
			start = end + 1;
		}
	}

	void FakeRegistry::Set(RegistryView view, wstring_view path, RegistryValue value)
	{
		AddKey(view, path);
		_keys[{view, lower(path)}].values.push_back(std::move(value));
	}

	void FakeRegistry::SetText(RegistryView view, wstring_view path, wstring_view name, wstring_view text, uint32_t type)
	{
		Set(view, path, textValue(name, text, type));
	}

	void FakeRegistry::SetDword(RegistryView view, wstring_view path, wstring_view name, uint32_t value)
	{
		Set(view, path, dwordValue(name, value));
	}

	void FakeRegistry::MakeUnreadable(RegistryView view, wstring_view path)
	{
		AddKey(view, path);
		_keys[{view, lower(path)}].isUnreadable = true;
	}

	void FakeRegistry::MakeUnlistable(RegistryView view, wstring_view path)
	{
		AddKey(view, path);
		_keys[{view, lower(path)}].isUnlistable = true;
	}

	RegistryResult<vector<wstring>> FakeRegistry::Subkeys(RegistryView view, wstring_view path) const
	{
		const wstring key = lower(path);
		const auto found = _keys.find({view, key});
		if (found == _keys.end())
			return unexpected{LSTATUS{ERROR_FILE_NOT_FOUND}};
		if (found->second.isUnlistable)
			return unexpected{LSTATUS{ERROR_ACCESS_DENIED}};
		vector<wstring> names;
		const wstring prefix = key + L"\\";
		for (const auto& [where, entry] : _keys)
			if (where.first == view && where.second.starts_with(prefix) && where.second.find(L'\\', prefix.size()) == wstring::npos)
				names.push_back(entry.name);
		return names;
	}

	RegistryResult<vector<RegistryValue>> FakeRegistry::Values(RegistryView view, wstring_view path) const
	{
		const auto found = _keys.find({view, lower(path)});
		if (found == _keys.end())
			return unexpected{LSTATUS{ERROR_FILE_NOT_FOUND}};
		if (found->second.isUnreadable)
			return unexpected{LSTATUS{ERROR_ACCESS_DENIED}};
		return found->second.values;
	}

	RegistryValue textValue(wstring_view name, wstring_view text, uint32_t type)
	{
		RegistryValue value{wstring(name), type, {}};
		for (const wchar_t character : wstring(text) + L'\0') {
			value.data.push_back(static_cast<std::byte>(character & 0xFF));
			value.data.push_back(static_cast<std::byte>((character >> 8) & 0xFF));
		}
		return value;
	}

	RegistryValue dwordValue(wstring_view name, uint32_t number)
	{
		RegistryValue value{wstring(name), REG_DWORD, vector<std::byte>(4)};
		put(value.data, 0, number, 4);
		return value;
	}

	PeSpec peSpec(uint16_t machine, bool isDll, vector<string> exports, optional<uint32_t> clrFlags, uint32_t certificateSize)
	{
		PeSpec spec;
		spec.machine = machine;
		spec.isDll = isDll;
		spec.exports = std::move(exports);
		spec.clrFlags = clrFlags;
		spec.certificateSize = certificateSize;
		return spec;
	}

	wstring written(wstring_view name, const PeSpec& spec)
	{
		const wstring path = scratchFile(name);
		writeBytes(path, buildPe(spec));
		return path;
	}

	vector<std::byte> buildPe(const PeSpec& spec)
	{
		constexpr size_t header = 0x40;
		constexpr size_t optional = header + 4 + 20;
		constexpr size_t raw = 0x400;
		constexpr uint32_t address = 0x1000;
		vector<std::byte> bytes(0x1400);
		put(bytes, 0, 0x5A4D, 2);
		put(bytes, 0x3C, header, 4);
		put(bytes, header, 0x00004550, 4);
		put(bytes, header + 4, spec.machine, 2);
		put(bytes, header + 6, 1, 2);
		const bool isPe32Plus = spec.machine != IMAGE_FILE_MACHINE_I386;
		const size_t optionalSize = isPe32Plus ? 0xF0 : 0xE0;
		put(bytes, header + 20, static_cast<uint32_t>(optionalSize), 2);
		put(bytes, header + 22, spec.isDll ? 0x2002 : 0x0002, 2);
		put(bytes, optional, isPe32Plus ? 0x020B : 0x010B, 2);
		const size_t count = optional + (isPe32Plus ? 108 : 92);
		put(bytes, count, 16, 4);
		const size_t directories = count + 4;
		const size_t sectionTable = optional + optionalSize;
		put(bytes, sectionTable + 8, 0x1000, 4);
		put(bytes, sectionTable + 12, address, 4);
		put(bytes, sectionTable + 16, 0x1000, 4);
		put(bytes, sectionTable + 20, raw, 4);
		if (!spec.exports.empty()) {
			put(bytes, directories, address, 4);
			put(bytes, directories + 4, 40, 4);
			put(bytes, raw + 24, static_cast<uint32_t>(spec.exports.size()), 4);
			put(bytes, raw + 32, address + 0x100, 4);
			uint32_t name = address + 0x200;
			for (size_t index = 0; index < spec.exports.size(); ++index) {
				put(bytes, raw + 0x100 + (index * 4), name, 4);
				for (const char character : spec.exports[index])
					bytes[raw + (name++ - address)] = static_cast<std::byte>(character);
				++name;
			}
		}
		if (spec.certificateSize != 0) {
			put(bytes, directories + 32, 0x1400, 4);
			put(bytes, directories + 36, spec.certificateSize, 4);
		}
		if (spec.clrFlags) {
			put(bytes, directories + (14 * 8), address + 0x800, 4);
			put(bytes, directories + (14 * 8) + 4, 72, 4);
			put(bytes, raw + 0x800 + 16, *spec.clrFlags, 4);
		}
		return bytes;
	}

	void writeBytes(wstring_view path, span<const std::byte> bytes)
	{
		const wstring name(path);
		const ScopedHandle file(systemApi(), CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
		DWORD written = 0;
		WriteFile(file.Get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
	}

	OsInfo x64Os()
	{
		return OsInfo{IMAGE_FILE_MACHINE_AMD64, false, L"C:\\Windows"};
	}

	OsInfo realOs()
	{
		return queryOs(systemApi()).value_or(OsInfo{});
	}

	wstring devicePath(wstring_view key)
	{
		return wstring(j2534::supportKey0404) + L"\\" + wstring(key);
	}
}

namespace tests {
	RegistryView nativeView()
	{
		return sizeof(void*) == 8 ? RegistryView::BITS_64 : RegistryView::BITS_32;
	}

	RegistryView otherView()
	{
		return sizeof(void*) == 8 ? RegistryView::BITS_32 : RegistryView::BITS_64;
	}

	uint16_t nativeMachine()
	{
		return sizeof(void*) == 8 ? IMAGE_FILE_MACHINE_AMD64 : IMAGE_FILE_MACHINE_I386;
	}

	bool has(const vector<Finding>& findings, string_view code)
	{
		return ranges::any_of(findings, [code](const Finding& item) { return item.code == code; });
	}

	Registration device(wstring_view key, wstring_view library, RegistryView view)
	{
		Registration entry;
		entry.view = view;
		entry.key = key;
		entry.values = {textValue(L"Vendor", L"Acme Corp"), textValue(L"Name", key), textValue(L"FunctionLibrary", library),
						textValue(L"ConfigApplication", config().tool), dwordValue(L"CAN", 1)};
		return entry;
	}
}
