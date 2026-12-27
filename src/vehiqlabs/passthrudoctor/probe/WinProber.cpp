#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"
#include "vehiqlabs/passthrudoctor/probe/Prober.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

using namespace std;

namespace vehiqlabs::passthrudoctor::probe {
	namespace {
		constexpr DWORD pollIntervalMs = 20;
		constexpr DWORD exitWaitMs = 5000;
		constexpr DWORD pipeSize = 65536;
		constexpr UINT terminatedCode = 1;
		constexpr DWORD_PTR handleListAttribute = PROC_THREAD_ATTRIBUTE_HANDLE_LIST;

		unexpected<DWORD> startFailure()
		{
			return unexpected{GetLastError()};
		}

		void drain(const Win32Api& api, HANDLE pipe, string& output)
		{
			array<char, 4096> chunk{};
			DWORD available = 0;
			while (output.size() < outputLimit && api.peekPipe(pipe, nullptr, 0, nullptr, &available, nullptr) != FALSE && available > 0) {
				DWORD read = 0;
				if (api.readFile(pipe, chunk.data(), static_cast<DWORD>(chunk.size()), &read, nullptr) == FALSE)
					return;
				output.append(chunk.data(), read);
			}
		}

		class AttributeList final {
		public:
			AttributeList(const Win32Api& api, span<HANDLE> inherited)
				: _api(&api), _storage(StorageFor(api)), _list(reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(_storage.data())),
				  _isInitialized(Initialize(api, _list, _storage.size())),
				  _isReady(_isInitialized && api.updateAttribute(_list, 0, handleListAttribute, static_cast<void*>(inherited.data()),
																 inherited.size_bytes(), nullptr, nullptr) != FALSE)
			{
			}
			AttributeList(const AttributeList&) = delete;
			AttributeList& operator=(const AttributeList&) = delete;
			AttributeList(AttributeList&&) = delete;
			AttributeList& operator=(AttributeList&&) = delete;
			~AttributeList()
			{
				if (_isInitialized)
					_api->deleteAttributes(_list);
			}

			[[nodiscard]] LPPROC_THREAD_ATTRIBUTE_LIST Get() const
			{
				return _isReady ? _list : nullptr;
			}

		private:
			static vector<std::byte> StorageFor(const Win32Api& api)
			{
				SIZE_T size = 0;
				api.initializeAttributes(nullptr, 1, 0, &size);
				return vector<std::byte>(size);
			}

			static bool Initialize(const Win32Api& api, LPPROC_THREAD_ATTRIBUTE_LIST list, SIZE_T size)
			{
				return size != 0 && api.initializeAttributes(list, 1, 0, &size) != FALSE;
			}

			const Win32Api* _api;
			vector<std::byte> _storage;
			LPPROC_THREAD_ATTRIBUTE_LIST _list;
			bool _isInitialized;
			bool _isReady;
		};

		bool limitJob(const Win32Api& api, HANDLE job)
		{
			JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
			limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
			return api.setJobInformation(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) != FALSE;
		}
	}

	wstring quoteArgument(wstring_view argument)
	{
		wstring out = L"\"";
		size_t slashes = 0;
		for (const wchar_t character : argument) {
			if (character == L'\\') {
				++slashes;
				continue;
			}
			out.append(character == L'"' ? (slashes * 2) + 1 : slashes, L'\\');
			out += character;
			slashes = 0;
		}
		out.append(slashes * 2, L'\\');
		out += L'"';
		return out;
	}

	RunOutcome WinProber::Run(wstring_view helper, wstring_view library, uint32_t timeoutMs) const
	{
		const Win32Api& api = *_api;
		HANDLE readEnd = nullptr;
		HANDLE writeEnd = nullptr;
		if (api.createPipe(&readEnd, &writeEnd, nullptr, pipeSize) == FALSE)
			return startFailure();
		const ScopedHandle readPipe(api, readEnd);
		ScopedHandle writePipe(api, writeEnd);
		SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
		const ScopedHandle nul(
			api, api.createFile(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, 0, nullptr));
		const ScopedHandle job(api, api.createJob(nullptr, nullptr));
		if (!nul.IsValid() || !job.IsValid() || !limitJob(api, job.Get()) ||
			api.setHandleInformation(writeEnd, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) == FALSE)
			return startFailure();
		array<HANDLE, 2> inherited = {writeEnd, nul.Get()};
		const AttributeList attributes(api, inherited);
		if (attributes.Get() == nullptr)
			return startFailure();
		STARTUPINFOEXW startup{};
		startup.StartupInfo.cb = sizeof(startup);
		startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
		startup.StartupInfo.hStdInput = nul.Get();
		startup.StartupInfo.hStdOutput = nul.Get();
		startup.StartupInfo.hStdError = nul.Get();
		startup.lpAttributeList = attributes.Get();
		const wstring program(helper);
		wstring command = quoteArgument(helper) + L" --probe " + quoteArgument(library) + L" " + to_wstring(HandleToULong(writeEnd));
		PROCESS_INFORMATION started{};
		if (api.createProcess(program.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
							  nullptr, nullptr, &startup.StartupInfo, &started) == FALSE)
			return startFailure();
		const ScopedHandle process(api, started.hProcess);
		const ScopedHandle thread(api, started.hThread);
		if (api.assignToJob(job.Get(), process.Get()) == FALSE || api.resumeThread(thread.Get()) == static_cast<DWORD>(-1)) {
			const unexpected<DWORD> failed = startFailure();
			api.terminateProcess(process.Get(), terminatedCode);
			return failed;
		}
		writePipe.Reset();
		RunResult result;
		const ULONGLONG deadline = api.tickCount() + timeoutMs;
		while (api.wait(process.Get(), pollIntervalMs) != WAIT_OBJECT_0) {
			drain(api, readPipe.Get(), result.output);
			if (api.tickCount() >= deadline) {
				result.hasTimedOut = true;
				break;
			}
		}
		api.terminateJob(job.Get(), terminatedCode);
		api.wait(process.Get(), exitWaitMs);
		drain(api, readPipe.Get(), result.output);
		api.getExitCode(process.Get(), &result.exitCode);
		return result;
	}
}
