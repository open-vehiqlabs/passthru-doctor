#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	enum class FileProblem : std::uint8_t {
		MISSING,
		UNREADABLE,
		TOO_LARGE,
	};

	struct FileError final {
		FileProblem problem = FileProblem::UNREADABLE;
		DWORD code = 0;
	};

	inline constexpr std::uint64_t librarySizeLimit = 256ULL * 1024ULL * 1024ULL;

	[[nodiscard]] std::expected<std::vector<std::byte>, FileError> readFile(const Win32Api& api, std::wstring_view path, std::uint64_t limit);
	[[nodiscard]] bool fileExists(const Win32Api& api, std::wstring_view path);
	[[nodiscard]] std::wstring expandEnvironment(const Win32Api& api, std::wstring_view text);
	[[nodiscard]] bool isCompletePath(std::wstring_view path);
	[[nodiscard]] std::wstring folderOf(std::wstring_view path);
}
