#include "vehiqlabs/passthrudoctor/Registry.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		class OpenKey final {
		public:
			OpenKey(const Win32Api& api, HKEY root, REGSAM view, wstring_view path) : _api(&api)
			{
				const wstring name(path);
				_status = api.regOpenKey(root, name.c_str(), 0, KEY_READ | view, &_key);
				if (_status == ERROR_SUCCESS)
					_status = api.regQueryInfoKey(_key, nullptr, nullptr, nullptr, &_subkeyCount, &_subkeyLength, nullptr, &_valueCount, &_valueNameLength,
												  &_valueLength, nullptr, nullptr);
				if (_status == ERROR_SUCCESS && (_subkeyCount > registrySubkeyLimit || _valueCount > registryValueCountLimit))
					_status = registryLimitStatus;
			}
			OpenKey(const OpenKey&) = delete;
			OpenKey& operator=(const OpenKey&) = delete;
			OpenKey(OpenKey&&) = delete;
			OpenKey& operator=(OpenKey&&) = delete;
			~OpenKey()
			{
				if (_key != nullptr)
					_api->regCloseKey(_key);
			}

			[[nodiscard]] LSTATUS Status() const
			{
				return _status;
			}

			[[nodiscard]] RegistryResult<vector<wstring>> ReadSubkeys() const
			{
				vector<wstring> names;
				for (DWORD index = 0; index < _subkeyCount; ++index) {
					wstring name(_subkeyLength + 1, L'\0');
					DWORD length = _subkeyLength + 1;
					const LSTATUS status = _api->regEnumKey(_key, index, name.data(), &length, nullptr, nullptr, nullptr, nullptr);
					if (status != ERROR_SUCCESS)
						return unexpected{status};
					name.resize(length);
					names.push_back(std::move(name));
				}
				return names;
			}

			[[nodiscard]] RegistryResult<vector<RegistryValue>> ReadValues() const
			{
				vector<RegistryValue> values;
				wstring name(_valueNameLength + 1, L'\0');
				vector<std::byte> data(min(_valueLength, registryValueSizeLimit));
				size_t total = 0;
				for (DWORD index = 0; index < _valueCount; ++index) {
					DWORD nameLength = _valueNameLength + 1;
					DWORD dataLength = 0;
					DWORD type = 0;
					LSTATUS status = _api->regEnumValue(_key, index, name.data(), &nameLength, nullptr, &type, nullptr, &dataLength);
					if (status != ERROR_SUCCESS)
						return unexpected{status};
					RegistryValue value{name.substr(0, nameLength), type, {}, true};
					if (dataLength <= registryValueSizeLimit && total + dataLength <= registryKeySizeLimit) {
						nameLength = _valueNameLength + 1;
						dataLength = static_cast<DWORD>(data.size());
						status =
							_api->regEnumValue(_key, index, name.data(), &nameLength, nullptr, &type, reinterpret_cast<BYTE*>(data.data()), &dataLength);
						if (status != ERROR_SUCCESS)
							return unexpected{status};
						value.data.assign(data.begin(), data.begin() + static_cast<ptrdiff_t>(dataLength));
						value.isOversized = false;
						total += dataLength;
					}
					values.push_back(std::move(value));
				}
				return values;
			}

		private:
			const Win32Api* _api;
			HKEY _key = nullptr;
			LSTATUS _status = ERROR_SUCCESS;
			DWORD _subkeyCount = 0;
			DWORD _subkeyLength = 0;
			DWORD _valueCount = 0;
			DWORD _valueNameLength = 0;
			DWORD _valueLength = 0;
		};

		REGSAM viewFlag(bool splitsViews, RegistryView view)
		{
			if (!splitsViews)
				return 0;
			return view == RegistryView::BITS_32 ? KEY_WOW64_32KEY : KEY_WOW64_64KEY;
		}
	}

	RegistryResult<vector<wstring>> WinRegistry::Subkeys(RegistryView view, wstring_view path) const
	{
		const OpenKey key(*_api, _root, viewFlag(_splitsViews, view), path);
		if (key.Status() != ERROR_SUCCESS)
			return unexpected{key.Status()};
		return key.ReadSubkeys();
	}

	RegistryResult<vector<RegistryValue>> WinRegistry::Values(RegistryView view, wstring_view path) const
	{
		const OpenKey key(*_api, _root, viewFlag(_splitsViews, view), path);
		if (key.Status() != ERROR_SUCCESS)
			return unexpected{key.Status()};
		return key.ReadValues();
	}
}
