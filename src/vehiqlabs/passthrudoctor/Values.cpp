#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		const string reinstall =
			"Reinstall the driver of the device. If that does not help, ask its vendor for a driver that registers itself completely.";

		wstring readText(EntryReport& entry, span<const RegistryValue> values, wstring_view name, Severity missing)
		{
			const RegistryValue* const value = findValue(values, name);
			if (value != nullptr && value->isOversized)
				return {};
			const auto text = value == nullptr ? nullopt : stringData(*value);
			if (value != nullptr && !text)
				entry.findings.push_back({missing, "value-not-text", "The value " + utf8(name) + " is not a text value.", reinstall});
			else if (!text || text->empty())
				entry.findings.push_back({missing, "value-missing", "The value " + utf8(name) + " is missing or empty.", reinstall});
			return text.value_or(wstring{});
		}

		// SAE J2534-1:2004 9.2
		void readProtocols0404(EntryReport& entry)
		{
			for (const wstring_view name : j2534::protocolValues) {
				const RegistryValue* const value = findValue(entry.source.values, name);
				if (value != nullptr && value->isOversized)
					continue;
				const auto channels = value == nullptr ? nullopt : dwordData(*value);
				if (value != nullptr && !channels)
					entry.findings.push_back(
						{Severity::WARNING, "protocol-not-number", "The protocol value " + utf8(name) + " is not a DWORD number.", reinstall});
				if (channels.value_or(0) != 0)
					entry.protocols.push_back({utf8(name), *channels});
			}
		}

		// SAE J2534:2002 9.2
		void readProtocols0202(EntryReport& entry)
		{
			const wstring list = readText(entry, entry.source.values, j2534::protocolsSupportedValue, Severity::WARNING);
			size_t start = 0;
			while (start <= list.size()) {
				const size_t end = min(list.find(L',', start), list.size());
				wstring_view item = wstring_view(list).substr(start, end - start);
				item.remove_prefix(min(item.find_first_not_of(L' '), item.size()));
				item.remove_suffix(item.size() - (item.find_last_not_of(L' ') + 1));
				start = end + 1;
				if (item.empty())
					continue;
				const string name = utf8(item);
				const auto known = ranges::find_if(entry.protocols, [&name](const ProtocolCount& count) { return count.name == name; });
				if (known == entry.protocols.end())
					entry.protocols.push_back({name, 1});
				else
					++known->channels;
			}
		}
	}

	namespace {
		void reportOversized(EntryReport& entry, span<const RegistryValue> values, bool isVendorKey)
		{
			const string limit = "it is larger than the " + to_string(registryValueSizeLimit / 1024U) + " KiB, or the key larger than the " +
								 to_string(registryKeySizeLimit / (1024U * 1024U)) + " MiB, that PassThru Doctor reads";
			for (const RegistryValue& value : values) {
				const bool isStandard = j2534::isStandardValue(entry.source.api, isVendorKey, value.name);
				if (value.isOversized && isStandard)
					entry.findings.push_back({Severity::WARNING, "value-too-large",
											  "PassThru Doctor did not check the value " + utf8(value.name) + ": " + limit + ".", reinstall});
				else if (value.isOversized)
					entry.findings.push_back({Severity::NOTE, "vendor-value-too-large",
											  "PassThru Doctor did not read the vendor's own value " + utf8(value.name) + ": " + limit + ".", ""});
			}
		}
	}

	Finding unreadableKey(const string& subject, LSTATUS status)
	{
		if (status == registryLimitStatus)
			return {Severity::ERROR, "key-too-large",
					"PassThru Doctor did not read " + subject + ": it has more than " + to_string(registrySubkeyLimit) + " subkeys or more than " +
						to_string(registryValueCountLimit) + " values, more than PassThru Doctor reads.",
					"Remove old registrations with the uninstallers of their vendors."};
		return {Severity::ERROR, "key-unreadable", "Windows did not let PassThru Doctor read " + subject + " (Windows error " + to_string(status) + ").",
				"Run PassThru Doctor again. If it happens again, check the permissions of that registry key."};
	}

	EntryReport describe(const Registration& source, const OsInfo& os, const Win32Api& api)
	{
		EntryReport entry;
		entry.source = source;
		entry.path = registrationPath(source, os.Is64Bit());
		if (!source.IsReadable()) {
			entry.findings.push_back(unreadableKey("this registration", source.readStatus));
			return entry;
		}
		reportOversized(entry, source.vendorValues, true);
		reportOversized(entry, source.values, false);
		const bool isV0202 = source.api == j2534::ApiVersion::V0202;
		const span<const RegistryValue> vendorValues = isV0202 ? span<const RegistryValue>(source.vendorValues) : source.values;
		entry.vendor = readText(entry, vendorValues, isV0202 ? j2534::nameValue : j2534::vendorValue, Severity::WARNING);
		entry.name = readText(entry, source.values, j2534::nameValue, Severity::WARNING);
		entry.config = readText(entry, source.values, j2534::configValue, Severity::WARNING);
		entry.libraryValue = readText(entry, source.values, j2534::libraryValue, Severity::ERROR);
		if (isV0202) {
			readProtocols0202(entry);
			entry.findings.push_back({Severity::NOTE, "api-0202",
									  "This registration follows the 2002 interface (API 02.02). Programs written for API 04.04 do not see it.",
									  "If your program needs API 04.04, install a newer driver from the vendor."});
		}
		else
			readProtocols0404(entry);
		if (entry.protocols.empty())
			entry.findings.push_back(
				{Severity::NOTE, "no-protocols", "The registration lists no protocols, so programs that choose devices by protocol do not offer it.", ""});
		const RegistryValue* const config = findValue(source.values, j2534::configValue);
		const wstring configPath = config != nullptr && config->type == REG_EXPAND_SZ ? os.Expand(api, source.view, entry.config) : entry.config;
		if (!entry.config.empty() && (os.IsHiddenFrom(source.view, configPath) || !fileExists(api, os.FilePath(source.view, configPath))))
			entry.findings.push_back(
				{Severity::WARNING, "config-not-found", "The configuration program " + utf8(configPath) + " does not exist.", reinstall});
		return entry;
	}
}
