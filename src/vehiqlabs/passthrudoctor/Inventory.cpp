#include "vehiqlabs/passthrudoctor/Inventory.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		wstring join(wstring_view left, wstring_view right)
		{
			wstring out(left);
			out += L'\\';
			out += right;
			return out;
		}

		vector<wstring> listed(const Registry& source, RegistryView view, wstring_view path, Inventory& out)
		{
			auto keys = source.Subkeys(view, path);
			if (keys)
				return std::move(*keys);
			if (keys.error() != ERROR_FILE_NOT_FOUND)
				out.unreadableKeys.push_back({view, wstring(path), keys.error()});
			return {};
		}

		Registration make(j2534::ApiVersion api, RegistryView view, wstring vendor, wstring key, RegistryResult<vector<RegistryValue>> values)
		{
			Registration entry;
			entry.api = api;
			entry.view = view;
			entry.vendorKey = std::move(vendor);
			entry.key = std::move(key);
			entry.readStatus = values ? ERROR_SUCCESS : values.error();
			entry.values = std::move(values).value_or(vector<RegistryValue>{});
			return entry;
		}

		// SAE J2534-1:2004 9.2
		void read0404(const Registry& source, RegistryView view, Inventory& out)
		{
			for (wstring& key : listed(source, view, j2534::supportKey0404, out)) {
				auto values = source.Values(view, join(j2534::supportKey0404, key));
				out.registrations.push_back(make(j2534::ApiVersion::V0404, view, {}, std::move(key), std::move(values)));
			}
		}

		// SAE J2534:2002 9.2
		void read0202(const Registry& source, RegistryView view, Inventory& out)
		{
			for (const wstring& vendor : listed(source, view, j2534::supportKey0202, out)) {
				const wstring vendorPath = join(j2534::supportKey0202, vendor);
				const wstring devicesPath = join(vendorPath, j2534::devicesKey);
				const auto devices = source.Subkeys(view, devicesPath);
				if (!devices && devices.error() != ERROR_FILE_NOT_FOUND) {
					out.unreadableKeys.push_back({view, devicesPath, devices.error()});
					continue;
				}
				if (!devices || devices->empty()) {
					out.emptyVendors.push_back({view, vendor});
					continue;
				}
				const auto vendorValues = source.Values(view, vendorPath);
				if (!vendorValues)
					out.unreadableKeys.push_back({view, vendorPath, vendorValues.error()});
				for (const wstring& device : *devices) {
					Registration entry = make(j2534::ApiVersion::V0202, view, vendor, device, source.Values(view, join(devicesPath, device)));
					entry.vendorValues = vendorValues.value_or(vector<RegistryValue>{});
					out.registrations.push_back(std::move(entry));
				}
			}
		}
	}

	Inventory readInventory(const Registry& source, span<const RegistryView> views)
	{
		Inventory out;
		for (const RegistryView view : views) {
			read0404(source, view, out);
			read0202(source, view, out);
			for (wstring& key : listed(source, view, j2534::supportKey0500, out))
				out.api0500.push_back({view, std::move(key)});
		}
		return out;
	}

	wstring registrationPath(const Registration& entry, bool splitsViews)
	{
		const bool isV0202 = entry.api == j2534::ApiVersion::V0202;
		const wstring_view support = isV0202 ? j2534::supportKey0202 : j2534::supportKey0404;
		const wstring_view software = L"SOFTWARE\\";
		wstring out = L"HKLM\\";
		out += software;
		if (splitsViews && entry.view == RegistryView::BITS_32)
			out += L"WOW6432Node\\";
		out += support.substr(software.size());
		if (isV0202)
			out = join(join(out, entry.vendorKey), j2534::devicesKey);
		return join(out, entry.key);
	}

	const RegistryValue* findValue(span<const RegistryValue> values, wstring_view name)
	{
		const auto found = ranges::find_if(values, [name](const RegistryValue& value) { return sameText(value.name, name); });
		return found == values.end() ? nullptr : &*found;
	}

	optional<wstring> stringData(const RegistryValue& value)
	{
		if (value.type != REG_SZ && value.type != REG_EXPAND_SZ)
			return nullopt;
		wstring text(value.data.size() / sizeof(wchar_t), L'\0');
		for (size_t index = 0; index < text.size(); ++index)
			text[index] = static_cast<wchar_t>(to_integer<unsigned>(value.data[2 * index]) | (to_integer<unsigned>(value.data[(2 * index) + 1]) << 8U));
		text.resize(min(text.size(), text.find(L'\0')));
		return text;
	}

	optional<uint32_t> dwordData(const RegistryValue& value)
	{
		if (value.type != REG_DWORD || value.data.size() != sizeof(uint32_t))
			return nullopt;
		uint32_t out = 0;
		memcpy(&out, value.data.data(), sizeof(out));
		return out;
	}
}
