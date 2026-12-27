#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Inventory.hpp"
#include "vehiqlabs/passthrudoctor/Registry.hpp"

#include <algorithm>
#include <string>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		LSTATUS WINAPI enumerateOnly(HKEY root, LPCWSTR path, DWORD options, REGSAM, PHKEY key)
		{
			return RegOpenKeyExW(root, path, options, KEY_ENUMERATE_SUB_KEYS, key);
		}

		LSTATUS WINAPI noKey(HKEY, DWORD, LPWSTR, LPDWORD, LPDWORD, LPWSTR, LPDWORD, PFILETIME)
		{
			return ERROR_MORE_DATA;
		}

		LSTATUS WINAPI noValue(HKEY, DWORD, LPWSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD)
		{
			return ERROR_MORE_DATA;
		}

		class AppHive final {
		public:
			AppHive() : _file(scratchFile(L"registry-test.hive"))
			{
				for (const wchar_t* suffix : {L"", L".LOG1", L".LOG2"})
					DeleteFileW((_file + suffix).c_str());
				expect(RegLoadAppKeyW(_file.c_str(), &_root, KEY_ALL_ACCESS, 0, 0) == ERROR_SUCCESS);
			}
			AppHive(const AppHive&) = delete;
			AppHive& operator=(const AppHive&) = delete;
			AppHive(AppHive&&) = delete;
			AppHive& operator=(AppHive&&) = delete;
			~AppHive()
			{
				RegCloseKey(_root);
			}

			[[nodiscard]] HKEY Root() const
			{
				return _root;
			}

			void Write(wstring_view path, const RegistryValue& value) const
			{
				HKEY key = nullptr;
				const wstring name(path);
				expect(RegCreateKeyExW(_root, name.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, nullptr) == ERROR_SUCCESS);
				const auto* data = reinterpret_cast<const BYTE*>(value.data.data());
				expect(RegSetValueExW(key, value.name.c_str(), 0, value.type, data, static_cast<DWORD>(value.data.size())) == ERROR_SUCCESS);
				RegCloseKey(key);
			}

		private:
			wstring _file;
			HKEY _root = nullptr;
		};

		const Test readsRegistry{"registry: reads keys and values of a hive", [] {
									 const AppHive hive;
									 hive.Write(devicePath(L"Acme - One"), textValue(L"FunctionLibrary", LR"(C:\Acme\acme32.dll)"));
									 hive.Write(devicePath(L"Acme - One"), dwordValue(L"CAN", 2));
									 hive.Write(devicePath(L"Acme - One"), RegistryValue{L"Empty", REG_SZ, {}});
									 for (const bool split : {false, true}) {
										 const WinRegistry source(systemApi(), hive.Root(), split);
										 const auto keys = source.Subkeys(RegistryView::BITS_32, j2534::supportKey0404);
										 expect(keys == vector<wstring>{L"Acme - One"});
										 const auto values = source.Values(RegistryView::BITS_64, devicePath(L"Acme - One"));
										 expect(values && values->size() == 3);
										 const RegistryValue* library = values ? findValue(*values, L"functionlibrary") : nullptr;
										 expect(library != nullptr && library->type == REG_SZ && stringData(*library) == LR"(C:\Acme\acme32.dll)");
										 expect(!source.Subkeys(RegistryView::BITS_64, L"SOFTWARE\\Absent"));
										 expect(!source.Values(RegistryView::BITS_64, L"SOFTWARE\\Absent"));
									 }
								 }};

		LSTATUS WINAPI noData(HKEY key, DWORD index, LPWSTR name, LPDWORD nameLength, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD dataLength)
		{
			return data == nullptr ? RegEnumValueW(key, index, name, nameLength, reserved, type, data, dataLength) : ERROR_MORE_DATA;
		}

		const Test reportsRegistryFailures{"registry: reports keys it cannot read", [] {
											   const AppHive hive;
											   hive.Write(devicePath(L"Acme - One"), dwordValue(L"CAN", 1));
											   Win32Api api;
											   api.regOpenKey = &enumerateOnly;
											   expect(!WinRegistry(api, hive.Root(), false).Subkeys(RegistryView::BITS_64, j2534::supportKey0404));
											   api = Win32Api{};
											   api.regEnumKey = &noKey;
											   expect(!WinRegistry(api, hive.Root(), false).Subkeys(RegistryView::BITS_64, j2534::supportKey0404));
											   api = Win32Api{};
											   api.regEnumValue = &noValue;
											   expect(!WinRegistry(api, hive.Root(), false).Values(RegistryView::BITS_64, devicePath(L"Acme - One")));
											   api.regEnumValue = &noData;
											   expect(!WinRegistry(api, hive.Root(), false).Values(RegistryView::BITS_64, devicePath(L"Acme - One")));
										   }};

		size_t oversized(const RegistryResult<vector<RegistryValue>>& values)
		{
			return values ? static_cast<size_t>(ranges::count_if(*values, [](const RegistryValue& value) { return value.isOversized; })) : 99;
		}

		const Test boundsKeys{"registry: reads at most the values and keys that a registration needs", [] {
								  const AppHive hive;
								  const WinRegistry source(systemApi(), hive.Root(), false);
								  constexpr size_t largestValue = 64U * 1024U;
								  const wstring big = devicePath(L"Big");
								  hive.Write(big, RegistryValue{L"Data", REG_BINARY, vector<std::byte>(largestValue)});
								  expect(oversized(source.Values(RegistryView::BITS_64, big)) == 0);
								  hive.Write(big, RegistryValue{L"Data", REG_BINARY, vector<std::byte>(largestValue + 1)});
								  hive.Write(big, textValue(L"Name", L"Big"));
								  const auto bigValues = source.Values(RegistryView::BITS_64, big);
								  expect(oversized(bigValues) == 1 && bigValues->at(0).data.empty() && stringData(bigValues->at(1)) == L"Big");
								  const wstring heavy = devicePath(L"Heavy");
								  for (int index = 0; index < 16; ++index)
									  hive.Write(heavy, RegistryValue{L"Value" + to_wstring(index), REG_BINARY, vector<std::byte>(largestValue)});
								  expect(oversized(source.Values(RegistryView::BITS_64, heavy)) == 0);
								  hive.Write(heavy, RegistryValue{L"Value16", REG_BINARY, vector<std::byte>(1)});
								  expect(oversized(source.Values(RegistryView::BITS_64, heavy)) == 1);
								  const wstring counted = devicePath(L"Counted");
								  for (int index = 0; index < 1024; ++index)
									  hive.Write(counted, dwordValue(L"Value" + to_wstring(index), 1));
								  expect(source.Values(RegistryView::BITS_64, counted).has_value());
								  hive.Write(counted, dwordValue(L"Value1024", 1));
								  expect(source.Values(RegistryView::BITS_64, counted).error() == ERROR_FILE_TOO_LARGE);
								  for (int index = 0; index < 4096; ++index)
									  hive.Write(L"Wide\\Key" + to_wstring(index), dwordValue(L"CAN", 1));
								  expect(source.Subkeys(RegistryView::BITS_64, L"Wide").has_value());
								  hive.Write(L"Wide\\Key4096", dwordValue(L"CAN", 1));
								  expect(source.Subkeys(RegistryView::BITS_64, L"Wide").error() == ERROR_FILE_TOO_LARGE);
							  }};
	}
}
