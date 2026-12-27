#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

namespace vehiqlabs::passthrudoctor {
	class ScopedHandle final {
	public:
		ScopedHandle(const Win32Api& api, HANDLE value) : _api(&api), _value(value)
		{
		}
		ScopedHandle(const ScopedHandle&) = delete;
		ScopedHandle& operator=(const ScopedHandle&) = delete;
		ScopedHandle(ScopedHandle&&) = delete;
		ScopedHandle& operator=(ScopedHandle&&) = delete;
		~ScopedHandle()
		{
			Reset();
		}

		[[nodiscard]] HANDLE Get() const
		{
			return _value;
		}
		[[nodiscard]] bool IsValid() const
		{
			return _value != nullptr && _value != INVALID_HANDLE_VALUE;
		}

		void Reset()
		{
			if (IsValid())
				_api->closeHandle(_value);
			_value = nullptr;
		}

	private:
		const Win32Api* _api;
		HANDLE _value;
	};
}
