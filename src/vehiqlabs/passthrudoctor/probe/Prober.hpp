#pragma once

#include "vehiqlabs/passthrudoctor/Win32Api.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace vehiqlabs::passthrudoctor::probe {
	struct RunResult final {
		bool hasTimedOut = false;
		DWORD exitCode = 0;
		std::string output;
	};

	using RunOutcome = std::expected<RunResult, DWORD>;

	class Prober {
	public:
		Prober() = default;
		Prober(const Prober&) = delete;
		Prober& operator=(const Prober&) = delete;
		Prober(Prober&&) = delete;
		Prober& operator=(Prober&&) = delete;
		virtual ~Prober() = default;

		[[nodiscard]] virtual RunOutcome Run(std::wstring_view helper, std::wstring_view library, std::uint32_t timeoutMs) const = 0;
	};

	class WinProber final : public Prober {
	public:
		explicit WinProber(const Win32Api& api) : _api(&api)
		{
		}

		[[nodiscard]] RunOutcome Run(std::wstring_view helper, std::wstring_view library, std::uint32_t timeoutMs) const override;

	private:
		const Win32Api* _api;
	};

	inline constexpr std::size_t outputLimit = 65536;

	[[nodiscard]] std::wstring quoteArgument(std::wstring_view argument);
}
