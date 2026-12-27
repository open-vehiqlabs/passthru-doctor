#include "vehiqlabs/passthrudoctor/probe/Child.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/j2534/J2534.hpp"
#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

#include <algorithm>
#include <array>
#include <string>

using namespace std;

namespace vehiqlabs::passthrudoctor::probe {
	namespace {
		using OpenFunction = long(WINAPI*)(void*, unsigned long*);
		using CloseFunction = long(WINAPI*)(unsigned long);
		using ReadVersionFunction = long(WINAPI*)(unsigned long, char*, char*, char*);
		using LastErrorFunction = long(WINAPI*)(char*);
		using IoctlFunction = long(WINAPI*)(unsigned long, unsigned long, void*, void*);

		constexpr size_t textBuffer = 1024;
		static_assert(textBuffer >= j2534::textBufferMinimum);
		using VersionText = array<char, textBuffer>;

		class Channel final {
		public:
			Channel(const Win32Api& api, HANDLE output) : _api(&api), _output(output)
			{
			}

			void Send(string_view tag, string_view first = {}, string_view second = {}, string_view third = {}) const
			{
				const string text = record(tag, first, second, third);
				DWORD written = 0;
				_api->writeFile(_output, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
			}

		private:
			const Win32Api* _api;
			HANDLE _output;
		};

		string_view terminated(VersionText& buffer)
		{
			buffer.back() = '\0';
			return {buffer.data()};
		}

		struct Functions final {
			OpenFunction open = nullptr;
			CloseFunction close = nullptr;
			ReadVersionFunction readVersion = nullptr;
			LastErrorFunction getLastError = nullptr;
			IoctlFunction ioctl = nullptr;
		};

		FARPROC resolve(const Win32Api& api, HMODULE library, const char* name, const Channel& out, bool& isComplete)
		{
			const FARPROC address = api.getProcAddress(library, name);
			if (address == nullptr) {
				out.Send(missingRecord, name);
				isComplete = false;
			}
			return address;
		}

		// SAE J2534-1:2004 7.2.13
		void reportLastError(const Channel& out, LastErrorFunction getLastError)
		{
			VersionText description{};
			if (getLastError(description.data()) == static_cast<long>(j2534::statusNoerror))
				out.Send(lastErrorRecord, hex(terminated(description)));
		}

		bool sendReturn(const Channel& out, string_view function, long code, LastErrorFunction getLastError)
		{
			out.Send(returnRecord, function, to_string(static_cast<unsigned long>(code)));
			if (code != static_cast<long>(j2534::statusNoerror))
				reportLastError(out, getLastError);
			return code == static_cast<long>(j2534::statusNoerror);
		}

		// SAE J2534-1:2004 7.2.1
		// SAE J2534-1:2004 7.2.2
		// SAE J2534-1:2004 7.2.12
		// SAE J2534-1:2004 7.3.3
		void probeDevice(const Channel& out, const Functions& driver)
		{
			unsigned long device = 0;
			out.Send(callRecord, "PassThruOpen");
			if (!sendReturn(out, "PassThruOpen", driver.open(nullptr, &device), driver.getLastError))
				return;
			VersionText firmware{};
			VersionText dll{};
			VersionText version{};
			out.Send(callRecord, "PassThruReadVersion");
			if (sendReturn(out, "PassThruReadVersion", driver.readVersion(device, firmware.data(), dll.data(), version.data()), driver.getLastError))
				out.Send(versionsRecord, hex(terminated(firmware)), hex(terminated(dll)), hex(terminated(version)));
			unsigned long millivolts = 0;
			out.Send(callRecord, "PassThruIoctl");
			if (sendReturn(out, "PassThruIoctl", driver.ioctl(device, j2534::readVbatt, nullptr, &millivolts), driver.getLastError))
				out.Send(batteryRecord, to_string(millivolts));
			out.Send(callRecord, "PassThruClose");
			static_cast<void>(sendReturn(out, "PassThruClose", driver.close(device), driver.getLastError));
		}

		void probeLibrary(const Win32Api& api, const Channel& out, wstring_view library)
		{
			const wstring path(library);
			const wstring folder = folderOf(path);
			if (api.setDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS) == FALSE ||
				api.addDllDirectory(folder.c_str()) == nullptr) {
				out.Send(loadFailedRecord, to_string(GetLastError()));
				return;
			}
			const HMODULE module = api.loadLibrary(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
			if (module == nullptr) {
				out.Send(loadFailedRecord, to_string(GetLastError()));
				return;
			}
			bool isComplete = true;
			Functions driver;
			driver.open = reinterpret_cast<OpenFunction>(resolve(api, module, "PassThruOpen", out, isComplete));
			driver.close = reinterpret_cast<CloseFunction>(resolve(api, module, "PassThruClose", out, isComplete));
			driver.readVersion = reinterpret_cast<ReadVersionFunction>(resolve(api, module, "PassThruReadVersion", out, isComplete));
			driver.getLastError = reinterpret_cast<LastErrorFunction>(resolve(api, module, "PassThruGetLastError", out, isComplete));
			driver.ioctl = reinterpret_cast<IoctlFunction>(resolve(api, module, "PassThruIoctl", out, isComplete));
			if (isComplete)
				probeDevice(out, driver);
		}
	}

	int runChild(const Win32Api& api, wstring_view library, HANDLE output)
	{
		const Channel out(api, output);
		probeLibrary(api, out, library);
		out.Send(doneRecord);
		return 0;
	}
}
