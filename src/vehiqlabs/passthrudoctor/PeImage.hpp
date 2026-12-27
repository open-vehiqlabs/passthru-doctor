#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	enum class PeError : std::uint8_t {
		NOT_PE,
		DAMAGED,
		BAD_EXPORT_TABLE,
	};

	struct PeImage final {
		std::uint16_t machine = 0;
		bool isDll = false;
		bool isIlOnly = false;
		bool requires32Bit = false;
		bool hasCertificate = false;
		std::vector<std::string> exports;
	};

	[[nodiscard]] std::expected<PeImage, PeError> parsePe(std::span<const std::byte> file);
}
