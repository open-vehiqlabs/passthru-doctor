#pragma once

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/Inventory.hpp"
#include "vehiqlabs/passthrudoctor/PeImage.hpp"
#include "vehiqlabs/passthrudoctor/Signature.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	enum class Severity : std::uint8_t {
		ERROR,
		WARNING,
		NOTE,
	};

	struct Finding final {
		Severity level = Severity::NOTE;
		std::string code;
		std::string problem;
		std::string fix;
	};

	struct ProtocolCount final {
		std::string name;
		std::uint32_t channels = 0;
	};

	struct LibraryReport final {
		std::wstring path;
		std::optional<FileError> fileError;
		std::optional<PeError> formatError;
		std::uint16_t machine = 0;
		bool isSignatureChecked = false;
		Signature signedBy;
		SignatureKind signatureKind = SignatureKind::NONE;
		std::vector<std::string> missingExports;

		[[nodiscard]] bool HasImage() const
		{
			return !fileError && !formatError;
		}
	};

	enum class DeviceOutcome : std::uint8_t {
		COMPLETED,
		NOT_STARTED,
		START_FAILED,
		CRASHED,
		TIMED_OUT,
		ENDED,
		UNREADABLE,
	};

	struct CallResult final {
		std::string function;
		std::uint32_t code = 0;
		std::string lastError;
	};

	struct DeviceReport final {
		DeviceOutcome outcome = DeviceOutcome::COMPLETED;
		std::string helper;
		std::string step;
		std::uint32_t detail = 0;
		std::vector<CallResult> calls;
		std::optional<std::string> firmwareVersion;
		std::optional<std::string> libraryVersion;
		std::optional<std::string> apiVersion;
		std::optional<std::uint32_t> batteryMillivolts;
	};

	struct EntryReport final {
		Registration source;
		std::wstring path;
		std::wstring vendor;
		std::wstring name;
		std::wstring libraryValue;
		std::wstring config;
		std::vector<ProtocolCount> protocols;
		std::optional<LibraryReport> library;
		std::optional<DeviceReport> device;
		std::vector<Finding> findings;
	};

	struct ProgramReport final {
		std::wstring path;
		std::uint16_t machine = 0;
		RegistryView view = RegistryView::BITS_64;
		std::vector<std::wstring> usable;
	};

	struct Report final {
		OsInfo os;
		std::vector<EntryReport> entries;
		std::vector<Finding> findings;
		std::vector<ListedKey> api0500;
		std::optional<ProgramReport> program;
	};

	[[nodiscard]] std::size_t count(const Report& result, Severity level);
}
