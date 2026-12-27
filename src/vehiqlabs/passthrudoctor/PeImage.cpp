#include "vehiqlabs/passthrudoctor/PeImage.hpp"

#include <algorithm>
#include <optional>

using namespace std;

namespace vehiqlabs::passthrudoctor {
	namespace {
		constexpr uint16_t dosSignature = 0x5A4D;
		constexpr uint32_t peSignature = 0x00004550;
		constexpr uint16_t pe32Magic = 0x010B;
		constexpr uint16_t pe32PlusMagic = 0x020B;
		constexpr uint16_t dllCharacteristic = 0x2000;
		constexpr size_t lfanewOffset = 0x3C;
		constexpr size_t fileHeaderSize = 20;
		constexpr size_t sectionHeaderSize = 40;
		constexpr size_t exportDirectorySize = 40;
		constexpr size_t clrHeaderSize = 72;
		constexpr uint32_t directoryLimit = 16;
		constexpr uint32_t exportDirectory = 0;
		constexpr uint32_t certificateDirectory = 4;
		constexpr uint32_t clrDirectory = 14;
		constexpr uint32_t nameLimit = 65536;
		constexpr size_t nameLengthLimit = 512;
		constexpr uint32_t clrIlOnly = 0x1;
		constexpr uint32_t clr32BitRequired = 0x2;

		class Reader final {
		public:
			explicit Reader(span<const std::byte> file) : _file(file)
			{
			}

			[[nodiscard]] uint16_t U16(uint64_t offset)
			{
				return static_cast<uint16_t>(Value(offset, 2));
			}
			[[nodiscard]] uint32_t U32(uint64_t offset)
			{
				return Value(offset, 4);
			}
			[[nodiscard]] bool HasFailed() const
			{
				return _hasFailed;
			}

			[[nodiscard]] string Text(uint64_t offset)
			{
				const auto rest = _file.subspan(static_cast<size_t>(min<uint64_t>(offset, _file.size())));
				const auto window = rest.first(min(rest.size(), nameLengthLimit));
				const auto end = ranges::find(window, std::byte{0});
				if (end == window.end()) {
					_hasFailed = true;
					return {};
				}
				string out;
				for (auto at = window.begin(); at != end; ++at)
					out += static_cast<char>(to_integer<unsigned char>(*at));
				return out;
			}

		private:
			uint32_t Value(uint64_t offset, uint64_t width)
			{
				if (offset > _file.size() || _file.size() - offset < width) {
					_hasFailed = true;
					return 0;
				}
				uint32_t result = 0;
				for (uint64_t index = width; index > 0; --index)
					result = (result << 8U) | to_integer<uint32_t>(_file[static_cast<size_t>(offset + index - 1)]);
				return result;
			}

			span<const std::byte> _file;
			bool _hasFailed = false;
		};

		struct Section final {
			uint32_t address = 0;
			uint32_t rawSize = 0;
			uint32_t rawOffset = 0;
		};

		struct Directory final {
			uint32_t address = 0;
			uint32_t size = 0;
		};

		struct Layout final {
			vector<Section> sections;
			vector<Directory> directories;

			[[nodiscard]] optional<uint64_t> Offset(uint32_t address, uint64_t length) const
			{
				for (const Section& candidate : sections)
					if (address >= candidate.address && uint64_t{address - candidate.address} + length <= candidate.rawSize)
						return uint64_t{candidate.rawOffset} + (address - candidate.address);
				return nullopt;
			}

			[[nodiscard]] Directory Entry(uint32_t index) const
			{
				return index < directories.size() ? directories[index] : Directory{};
			}
		};

		optional<Layout> readLayout(Reader& file, uint64_t header, PeImage& image)
		{
			image.machine = file.U16(header);
			const uint16_t sectionCount = file.U16(header + 2);
			const uint16_t optionalSize = file.U16(header + 16);
			image.isDll = (file.U16(header + 18) & dllCharacteristic) != 0;
			const uint64_t optional = header + fileHeaderSize;
			const uint16_t magic = file.U16(optional);
			if (magic != pe32Magic && magic != pe32PlusMagic)
				return nullopt;
			const uint64_t countOffset = optional + (magic == pe32PlusMagic ? 108U : 92U);
			Layout result;
			const uint32_t directoryCount = min(file.U32(countOffset), directoryLimit);
			for (uint32_t index = 0; index < directoryCount; ++index)
				result.directories.push_back({file.U32(countOffset + 4 + (index * 8U)), file.U32(countOffset + 8 + (index * 8U))});
			const uint64_t sections = optional + optionalSize;
			for (uint64_t index = 0; index < sectionCount; ++index) {
				const uint64_t entry = sections + (index * sectionHeaderSize);
				result.sections.push_back({file.U32(entry + 12), file.U32(entry + 16), file.U32(entry + 20)});
			}
			if (file.HasFailed())
				return nullopt;
			return result;
		}

		bool readClr(Reader& file, const Layout& imageLayout, PeImage& image)
		{
			const Directory clr = imageLayout.Entry(clrDirectory);
			if (clr.address == 0)
				return true;
			const auto at = imageLayout.Offset(clr.address, clrHeaderSize);
			const uint32_t flags = at ? file.U32(*at + 16) : 0;
			image.isIlOnly = (flags & clrIlOnly) != 0;
			image.requires32Bit = (flags & clr32BitRequired) != 0;
			return at.has_value() && !file.HasFailed();
		}

		bool readExports(Reader& file, const Layout& imageLayout, PeImage& image)
		{
			const Directory exports = imageLayout.Entry(exportDirectory);
			if (exports.address == 0)
				return true;
			const auto at = imageLayout.Offset(exports.address, exportDirectorySize);
			if (!at)
				return false;
			const uint32_t count = file.U32(*at + 24);
			const auto names = imageLayout.Offset(file.U32(*at + 32), uint64_t{count} * 4U);
			if (count > nameLimit || !names)
				return false;
			for (uint32_t index = 0; index < count; ++index) {
				const auto name = imageLayout.Offset(file.U32(*names + (uint64_t{index} * 4U)), 1);
				if (!name)
					return false;
				image.exports.push_back(file.Text(*name));
			}
			return !file.HasFailed();
		}
	}

	expected<PeImage, PeError> parsePe(span<const std::byte> file)
	{
		Reader input(file);
		PeImage image;
		const uint32_t header = input.U32(lfanewOffset);
		if (input.U16(0) != dosSignature || input.U32(header) != peSignature)
			return unexpected{PeError::NOT_PE};
		const auto imageLayout = readLayout(input, uint64_t{header} + 4, image);
		if (!imageLayout || !readClr(input, *imageLayout, image))
			return unexpected{PeError::DAMAGED};
		image.hasCertificate = imageLayout->Entry(certificateDirectory).size != 0;
		if (!readExports(input, *imageLayout, image))
			return unexpected{PeError::BAD_EXPORT_TABLE};
		return image;
	}
}
