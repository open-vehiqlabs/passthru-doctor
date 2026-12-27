#include "vehiqlabs/passthrudoctor/Checks.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		string listedKeys(span<const ListedKey> keys)
		{
			vector<string> items;
			for (const ListedKey& key : keys)
				items.push_back(utf8(key.key) + " (" + string(viewName(key.view)) + ")");
			return joinList(items);
		}

		bool sameApi(const EntryReport& left, const EntryReport& right)
		{
			return left.source.api == right.source.api;
		}

		bool sameDevice(const EntryReport& left, const EntryReport& right)
		{
			return sameApi(left, right) && sameText(left.source.vendorKey, right.source.vendorKey) && sameText(left.source.key, right.source.key);
		}

		wstring checkedPath(const EntryReport& entry, const OsInfo& os)
		{
			return entry.library ? os.FilePath(entry.source.view, entry.library->path) : wstring{};
		}

		void relateName(EntryReport& entry, const EntryReport& other)
		{
			if (entry.source.view == other.source.view && sameApi(entry, other) && !entry.name.empty() && sameText(entry.name, other.name))
				entry.findings.push_back(
					{Severity::WARNING, "duplicate-name",
					 "Another registration (" + utf8(other.path) + ") has the same name, so programs list two devices that look the same.",
					 "Uninstall old versions of the driver and keep the one the vendor ships now."});
		}

		void relateLibrary(EntryReport& entry, span<const EntryReport> entries, const OsInfo& os)
		{
			const wstring path = checkedPath(entry, os);
			const RegistryView otherView = entry.source.view == RegistryView::BITS_64 ? RegistryView::BITS_32 : RegistryView::BITS_64;
			vector<string> sharing;
			for (const EntryReport& other : entries)
				if (other.source.view == otherView && !path.empty() && sameText(path, checkedPath(other, os)))
					sharing.push_back(utf8(other.path));
			if (!sharing.empty())
				entry.findings.push_back(
					{Severity::ERROR, "library-in-both-views",
					 "The same DLL is also registered for " + string(viewName(otherView)) + " programs (" + joinList(sharing) +
						 "). A DLL is either 32-bit or 64-bit, so one kind of program cannot load it.",
					 "Reinstall the driver. The vendor's installer must register a 32-bit DLL for 32-bit programs and a 64-bit DLL for 64-bit programs."});
		}
	}

	void relate(Report& result)
	{
		for (EntryReport& entry : result.entries) {
			bool otherView = false;
			for (const EntryReport& other : result.entries) {
				if (&other == &entry)
					continue;
				relateName(entry, other);
				otherView = otherView || (other.source.view != entry.source.view && sameDevice(entry, other));
			}
			relateLibrary(entry, result.entries, result.os);
			const bool for32 = entry.source.view == RegistryView::BITS_32;
			if (result.os.Is64Bit() && !otherView)
				entry.findings.push_back({Severity::NOTE, for32 ? "only-32-bit-programs" : "only-64-bit-programs",
										  for32 ? "Only 32-bit programs can use this device: its driver is registered only for 32-bit programs."
												: "Only 64-bit programs can use this device: its driver is registered only for 64-bit programs.",
										  for32 ? "If your program is 64-bit, install the vendor's 64-bit driver."
												: "If your program is 32-bit, install the vendor's 32-bit driver."});
		}
	}

	void summarize(Report& result, const Inventory& found)
	{
		result.api0500 = found.api0500;
		if (found.registrations.empty() && found.api0500.empty())
			result.findings.push_back({Severity::ERROR, "no-drivers", "No pass-thru driver is registered on this PC.",
									   "Install the driver of your pass-thru device from its vendor, then run PassThru Doctor again."});
		if (!found.api0500.empty())
			result.findings.push_back(
				{Severity::NOTE, "api-0500-not-checked",
				 "This version of PassThru Doctor does not check the registrations for API 05.00: " + listedKeys(found.api0500) + ".", ""});
		for (const UnreadableKey& key : found.unreadableKeys)
			result.findings.push_back(unreadableKey(utf8(key.path) + " for " + string(viewName(key.view)) + " programs", key.status));
		for (const ListedKey& vendor : found.emptyVendors)
			result.findings.push_back(
				{Severity::WARNING, "vendor-without-devices",
				 "The vendor key " + utf8(vendor.key) + " for " + string(viewName(vendor.view)) + " programs (API 02.02) lists no devices.",
				 "Reinstall that vendor's driver, or remove it with the vendor's uninstaller."});
	}

	size_t count(const Report& result, Severity level)
	{
		const auto matches = [level](const Finding& item) { return item.level == level; };
		auto total = static_cast<size_t>(ranges::count_if(result.findings, matches));
		for (const EntryReport& entry : result.entries)
			total += static_cast<size_t>(ranges::count_if(entry.findings, matches));
		return total;
	}
}
