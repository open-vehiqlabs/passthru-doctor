#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Files.hpp"
#include "vehiqlabs/passthrudoctor/PeImage.hpp"

#include <algorithm>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		constexpr size_t optionalHeader = 0x58;
		constexpr size_t directoriesPlus = optionalHeader + 112;
		constexpr size_t exportRaw = 0x400;

		void put(vector<std::byte>& bytes, size_t offset, uint32_t value)
		{
			for (size_t index = 0; index < 4; ++index)
				bytes[offset + index] = static_cast<std::byte>((value >> (8U * index)) & 0xFFU);
		}

		optional<PeError> errorOf(const vector<std::byte>& bytes)
		{
			const auto image = parsePe(bytes);
			return image ? nullopt : optional<PeError>{image.error()};
		}

		const Test readsImages{"pe: reads machine, kind, exports, runtime flags and certificate", [] {
								   const auto x64 = parsePe(buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, exports0404())));
								   expect(x64 && x64->machine == IMAGE_FILE_MACHINE_AMD64 && x64->isDll);
								   expect(x64 && x64->exports == exports0404() && !x64->hasCertificate && !x64->isIlOnly);
								   const auto x86 = parsePe(buildPe(peSpec(IMAGE_FILE_MACHINE_I386, false, {}, 3, 8)));
								   expect(x86 && x86->machine == IMAGE_FILE_MACHINE_I386 && !x86->isDll);
								   expect(x86 && x86->isIlOnly && x86->requires32Bit && x86->hasCertificate && x86->exports.empty());
								   const auto any = parsePe(buildPe(peSpec(IMAGE_FILE_MACHINE_I386, true, {}, 1)));
								   expect(any && any->isIlOnly && !any->requires32Bit);
							   }};

		const Test refusesOtherFiles{"pe: refuses files that are not PE images", [] {
										 expect(errorOf({}) == PeError::NOT_PE);
										 vector<std::byte> bytes = buildPe(peSpec());
										 bytes[0] = std::byte{'X'};
										 expect(errorOf(bytes) == PeError::NOT_PE);
										 bytes = buildPe(peSpec());
										 bytes[0x40] = std::byte{'X'};
										 expect(errorOf(bytes) == PeError::NOT_PE);
										 bytes = buildPe(peSpec());
										 put(bytes, 0x3C, 0xFFFFFFF0);
										 expect(errorOf(bytes) == PeError::NOT_PE);
									 }};

		const Test findsDamage{"pe: reports damaged headers", [] {
								   vector<std::byte> bytes = buildPe(peSpec());
								   bytes[optionalHeader] = std::byte{0};
								   expect(errorOf(bytes) == PeError::DAMAGED);
								   bytes = buildPe(peSpec());
								   bytes.resize(0x60);
								   expect(errorOf(bytes) == PeError::DAMAGED);
								   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {}, 1));
								   put(bytes, directoriesPlus + (14 * 8), 0x9000);
								   expect(errorOf(bytes) == PeError::DAMAGED);
								   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {}, 1));
								   bytes.resize(0xC08);
								   expect(errorOf(bytes) == PeError::DAMAGED);
								   bytes = buildPe(peSpec());
								   put(bytes, optionalHeader + 108, 1);
								   expect(!errorOf(bytes));
							   }};

		const Test findsBadExports{"pe: reports damaged export tables", [] {
									   vector<std::byte> bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   put(bytes, directoriesPlus, 0x0800);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   put(bytes, directoriesPlus, 0x9000);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   put(bytes, exportRaw + 24, 70000);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   put(bytes, exportRaw + 32, 0x9000);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   put(bytes, exportRaw + 0x100, 0x9000);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   ranges::fill(bytes.begin() + 0x600, bytes.end(), std::byte{'A'});
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
									   bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"PassThruOpen"}));
									   bytes.resize(0x600);
									   expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
								   }};

		vector<std::byte> exportImage(uint32_t count, size_t nameLength)
		{
			constexpr size_t section = optionalHeader + 0xF0;
			constexpr size_t names = 0x40;
			const size_t text = names + (size_t{count} * 4);
			const size_t sectionSize = text + nameLength + 1;
			vector<std::byte> bytes = buildPe(peSpec(IMAGE_FILE_MACHINE_AMD64, true, {"A"}));
			bytes.resize(max(bytes.size(), exportRaw + sectionSize));
			put(bytes, section + 8, static_cast<uint32_t>(sectionSize));
			put(bytes, section + 16, static_cast<uint32_t>(sectionSize));
			put(bytes, exportRaw + 24, count);
			put(bytes, exportRaw + 32, static_cast<uint32_t>(0x1000 + names));
			for (size_t index = 0; index < count; ++index)
				put(bytes, exportRaw + names + (index * 4), static_cast<uint32_t>(0x1000 + text));
			ranges::fill_n(bytes.begin() + static_cast<ptrdiff_t>(exportRaw + text), static_cast<ptrdiff_t>(nameLength), std::byte{'A'});
			bytes[exportRaw + text + nameLength] = std::byte{0};
			return bytes;
		}

		const Test boundsExports{"pe: reads at most 65536 exports with names of at most 511 characters", [] {
									 const auto most = parsePe(exportImage(65536, 1));
									 expect(most && most->exports.size() == 65536);
									 expect(errorOf(exportImage(65537, 1)) == PeError::BAD_EXPORT_TABLE);
									 const auto longest = parsePe(exportImage(1, 511));
									 expect(longest && longest->exports.at(0).size() == 511);
									 expect(errorOf(exportImage(1, 512)) == PeError::BAD_EXPORT_TABLE);
								 }};

		const Test refusesWrappingOffsets{"pe: refuses a section whose file offset would wrap around", [] {
											  vector<std::byte> bytes(0x1400);
											  put(bytes, 0, 0x5A4D);
											  put(bytes, 0x3C, 0x40);
											  put(bytes, 0x40, 0x4550);
											  put(bytes, 0x44, 0x0001014C);
											  put(bytes, 0x54, 0x200200E0);
											  put(bytes, 0x58, 0x010B);
											  put(bytes, 0x58 + 92, 16);
											  constexpr size_t section = 0x58 + 0xE0;
											  put(bytes, section + 8, 0x10000000);
											  put(bytes, section + 12, 0x1000);
											  put(bytes, section + 16, 0x10000000);
											  put(bytes, section + 20, 0xFFFFF000);
											  put(bytes, 0x58 + 96, 0x2000);
											  put(bytes, 0x58 + 100, 40);
											  put(bytes, 24, 1);
											  put(bytes, 32, 0x2100);
											  put(bytes, 0x100, 0x2200);
											  const string name = "PassThruOpen";
											  ranges::transform(name, bytes.begin() + 0x200,
																[](char character) { return static_cast<std::byte>(character); });
											  expect(errorOf(bytes) == PeError::BAD_EXPORT_TABLE);
										  }};

		const Test readsFakeDriver{"pe: reads a built driver DLL", [] {
									   const auto file = readFile(systemApi(), fake(L"ok"), librarySizeLimit);
									   const auto parsed = file ? parsePe(*file) : unexpected{PeError::NOT_PE};
									   expect(parsed && parsed->isDll && parsed->exports.size() == exports0404().size());
								   }};
	}
}
