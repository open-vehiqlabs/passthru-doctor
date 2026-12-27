#pragma once

#include "vehiqlabs/passthrudoctor/Registry.hpp"
#include "vehiqlabs/passthrudoctor/j2534/J2534.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	struct Registration final {
		j2534::ApiVersion api = j2534::ApiVersion::V0404;
		RegistryView view = RegistryView::BITS_64;
		std::wstring vendorKey;
		std::wstring key;
		LSTATUS readStatus = ERROR_SUCCESS;
		std::vector<RegistryValue> values;
		std::vector<RegistryValue> vendorValues;

		[[nodiscard]] bool IsReadable() const
		{
			return readStatus == ERROR_SUCCESS;
		}
	};

	struct ListedKey final {
		RegistryView view = RegistryView::BITS_64;
		std::wstring key;
	};

	struct UnreadableKey final {
		RegistryView view = RegistryView::BITS_64;
		std::wstring path;
		LSTATUS status = ERROR_SUCCESS;
	};

	struct Inventory final {
		std::vector<Registration> registrations;
		std::vector<ListedKey> emptyVendors;
		std::vector<UnreadableKey> unreadableKeys;
		std::vector<ListedKey> api0500;
	};

	[[nodiscard]] Inventory readInventory(const Registry& source, std::span<const RegistryView> views);
	[[nodiscard]] std::wstring registrationPath(const Registration& entry, bool splitsViews);

	[[nodiscard]] const RegistryValue* findValue(std::span<const RegistryValue> values, std::wstring_view name);
	[[nodiscard]] std::optional<std::wstring> stringData(const RegistryValue& value);
	[[nodiscard]] std::optional<std::uint32_t> dwordData(const RegistryValue& value);
}
