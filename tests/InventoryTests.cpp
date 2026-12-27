#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Inventory.hpp"

#include <array>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		constexpr array<RegistryView, 2> both = {RegistryView::BITS_64, RegistryView::BITS_32};
		const wstring vendor0202 = wstring(j2534::supportKey0202) + L"\\Acme";

		// SAE J2534-1:2004 9.2
		const Test reads0404{"inventory: reads API 04.04 registrations of both views", [] {
								 FakeRegistry source;
								 source.SetText(RegistryView::BITS_64, devicePath(L"Acme - One"), L"Name", L"One");
								 source.SetText(RegistryView::BITS_32, devicePath(L"Acme - One"), L"Name", L"One");
								 source.MakeUnreadable(RegistryView::BITS_32, devicePath(L"Acme - Two"));
								 const Inventory found = readInventory(source, both);
								 expect(found.registrations.size() == 3 && found.api0500.empty() && found.emptyVendors.empty());
								 expect(found.registrations[0].view == RegistryView::BITS_64 && found.registrations[0].key == L"Acme - One");
								 expect(found.registrations[0].IsReadable() && found.registrations[0].values.size() == 1);
								 expect(found.registrations[2].key == L"Acme - Two" && !found.registrations[2].IsReadable());
								 expect(readInventory(source, span(both).last(1)).registrations.size() == 2);
							 }};

		// SAE J2534:2002 9.2
		const Test reads0202{"inventory: reads API 02.02 registrations and API 05.00 keys", [] {
								 FakeRegistry source;
								 source.SetText(RegistryView::BITS_32, vendor0202, L"Name", L"Acme Corp");
								 source.SetText(RegistryView::BITS_32, vendor0202 + LR"(\Devices\Serial)", L"Name", L"Acme Serial");
								 source.SetText(RegistryView::BITS_32, vendor0202 + LR"(\Devices\Ethernet)", L"Name", L"Acme Ethernet");
								 source.AddKey(RegistryView::BITS_32, wstring(j2534::supportKey0202) + LR"(\Empty\Devices)");
								 source.AddKey(RegistryView::BITS_32, wstring(j2534::supportKey0202) + L"\\Lonely");
								 source.AddKey(RegistryView::BITS_64, wstring(j2534::supportKey0500) + L"\\New - One");
								 const Inventory found = readInventory(source, both);
								 expect(found.registrations.size() == 2 && found.api0500.size() == 1 && found.api0500[0].key == L"New - One" &&
										found.emptyVendors.size() == 2);
								 const Registration& first = found.registrations[0];
								 expect(first.api == j2534::ApiVersion::V0202 && first.vendorKey == L"Acme" && first.vendorValues.size() == 1);
								 expect(registrationPath(first, true) == LR"(HKLM\SOFTWARE\WOW6432Node\PassThruSupport\Acme\Devices\)" + first.key);
							 }};

		const Test reportsUnreadableKeys{
			"inventory: reports keys it cannot list or read", [] {
				FakeRegistry source;
				source.MakeUnlistable(RegistryView::BITS_64, j2534::supportKey0404);
				source.MakeUnlistable(RegistryView::BITS_64, vendor0202 + L"\\Devices");
				source.MakeUnreadable(RegistryView::BITS_32, vendor0202);
				source.SetText(RegistryView::BITS_32, vendor0202 + LR"(\Devices\Serial)", L"Name", L"Acme Serial");
				const Inventory found = readInventory(source, both);
				expect(found.unreadableKeys.size() == 3 && found.registrations.size() == 1 && found.registrations[0].vendorValues.empty());
				expect(found.unreadableKeys[0].path == j2534::supportKey0404 && found.unreadableKeys[0].status == ERROR_ACCESS_DENIED);
			}};

		const Test showsPaths{"inventory: shows the registry path of a registration", [] {
								  Registration entry;
								  entry.key = L"Acme - One";
								  expect(registrationPath(entry, true) == LR"(HKLM\SOFTWARE\PassThruSupport.04.04\Acme - One)");
								  entry.view = RegistryView::BITS_32;
								  expect(registrationPath(entry, true) == LR"(HKLM\SOFTWARE\WOW6432Node\PassThruSupport.04.04\Acme - One)");
								  expect(registrationPath(entry, false) == LR"(HKLM\SOFTWARE\PassThruSupport.04.04\Acme - One)");
							  }};

		const Test decodesValues{"inventory: decodes text and number values", [] {
									 const vector<RegistryValue> values = {textValue(L"Name", L"One"), dwordValue(L"CAN", 2)};
									 expect(findValue(values, L"name") == &values[0] && findValue(values, L"Vendor") == nullptr);
									 expect(stringData(textValue(L"A", L"%P%\\x", REG_EXPAND_SZ)) == L"%P%\\x");
									 expect(!stringData(values[1]) && !dwordData(values[0]) && dwordData(values[1]) == 2U);
									 RegistryValue odd{L"A", REG_SZ, {std::byte{'A'}, std::byte{0}, std::byte{'B'}}};
									 expect(stringData(odd) == L"A");
									 odd.data.resize(2);
									 expect(stringData(odd) == L"A");
									 RegistryValue small{L"CAN", REG_DWORD, {std::byte{1}, std::byte{0}}};
									 expect(!dwordData(small));
								 }};
	}
}
