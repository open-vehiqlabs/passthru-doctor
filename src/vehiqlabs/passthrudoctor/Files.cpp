#include "vehiqlabs/passthrudoctor/Files.hpp"

#include "vehiqlabs/passthrudoctor/ScopedHandle.hpp"
#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <algorithm>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		bool isVolumeRoot(wstring_view folder)
		{
			const wstring_view extended = L"\\\\?\\";
			const bool isExtended = folder.starts_with(extended);
			wstring_view rest = folder.substr(isExtended ? extended.size() : 0);
			const bool isUnc = isExtended ? rest.size() >= 4 && sameText(rest.substr(0, 4), L"UNC\\") : rest.starts_with(L"\\\\");
			if (!isUnc)
				return rest.size() == 2 && rest[1] == L':';
			rest.remove_prefix(isExtended ? 4 : 2);
			return ranges::count_if(rest, [](wchar_t character) { return character == L'\\' || character == L'/'; }) == 1;
		}

		unexpected<FileError> failure(FileProblem problem, DWORD code)
		{
			return unexpected{FileError{problem, code}};
		}
	}

	expected<vector<std::byte>, FileError> readFile(const Win32Api& api, wstring_view path, uint64_t limit)
	{
		const wstring name(path);
		const ScopedHandle file(
			api, api.createFile(name.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
		if (!file.IsValid()) {
			const DWORD error = GetLastError();
			const bool isMissing = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
			return failure(isMissing ? FileProblem::MISSING : FileProblem::UNREADABLE, error);
		}
		LARGE_INTEGER size{};
		if (api.getFileSize(file.Get(), &size) == FALSE)
			return failure(FileProblem::UNREADABLE, GetLastError());
		if (static_cast<uint64_t>(size.QuadPart) > limit)
			return failure(FileProblem::TOO_LARGE, 0);
		vector<std::byte> bytes(static_cast<size_t>(size.QuadPart));
		DWORD read = 0;
		const auto wanted = static_cast<DWORD>(bytes.size());
		if (api.readFile(file.Get(), bytes.data(), wanted, &read, nullptr) == FALSE || read != wanted)
			return failure(FileProblem::UNREADABLE, GetLastError());
		return bytes;
	}

	bool fileExists(const Win32Api& api, wstring_view path)
	{
		const wstring name(path);
		const ScopedHandle file(api, api.createFile(name.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
													FILE_ATTRIBUTE_NORMAL, nullptr));
		return file.IsValid();
	}

	wstring expandEnvironment(const Win32Api& api, wstring_view text)
	{
		wstring source(text);
		const DWORD size = api.expandEnvironment(source.c_str(), nullptr, 0);
		wstring out(size, L'\0');
		if (size == 0 || api.expandEnvironment(source.c_str(), out.data(), size) != size)
			return source;
		out.resize(size - 1);
		return out;
	}

	bool isCompletePath(wstring_view path)
	{
		const bool hasDrive = path.size() >= 3 && path[1] == L':' && (path[2] == L'\\' || path[2] == L'/');
		return hasDrive || path.starts_with(LR"(\\)");
	}

	wstring folderOf(wstring_view path)
	{
		const size_t last = path.find_last_of(L"\\/");
		if (last == wstring_view::npos)
			return {};
		const wstring_view folder = path.substr(0, last);
		return wstring(isVolumeRoot(folder) ? path.substr(0, last + 1) : folder);
	}
}
