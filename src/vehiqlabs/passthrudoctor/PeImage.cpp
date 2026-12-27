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
			[[nodiscard]] uint64_t Size() const
			{
				return _file.size();
			}

			[[nodiscard]] optional<span<const std::byte>> Terminated(uint64_t offset, uint64_t room) const
			{
				const auto rest = _file.subspan(static_cast<size_t>(min<uint64_t>(offset, _file.size())));
				const auto window = rest.first(static_cast<size_t>(min<uint64_t>(rest.size(), room)));
				const auto end = ranges::find(window, std::byte{0});
				if (end == window.end())
					return nullopt;
				return window.first(static_cast<size_t>(end - window.begin()));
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

		struct Place final {
			uint64_t offset = 0;
			uint64_t room = 0;
		};

		struct Layout final {
			vector<Section> sections;
			vector<Directory> directories;

			[[nodiscard]] optional<Place> Find(uint32_t address) const
			{
				const auto after = ranges::upper_bound(sections, address, {}, &Section::address);
				if (after == sections.begin())
					return nullopt;
				const Section& candidate = *prev(after);
				const uint32_t into = address - candidate.address;
				if (into >= candidate.rawSize)
					return nullopt;
				return Place{uint64_t{candidate.rawOffset} + into, candidate.rawSize - into};
			}

			[[nodiscard]] optional<uint64_t> Offset(uint32_t address, uint64_t length) const
			{
				const auto place = Find(address);
				return place && length <= place->room ? optional<uint64_t>{place->offset} : nullopt;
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
			ranges::stable_sort(result.sections, {}, &Section::address);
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
			if (count == 0)
				return !file.HasFailed();
			const auto names = imageLayout.Offset(file.U32(*at + 32), uint64_t{count} * 4U);
			if (count > nameLimit || !names)
				return false;
			uint64_t total = 0;
			for (uint32_t index = 0; index < count; ++index) {
				const auto place = imageLayout.Find(file.U32(*names + (uint64_t{index} * 4U)));
				const auto name = place ? file.Terminated(place->offset, place->room) : nullopt;
				if (!name || name->size() + 1 > file.Size() - total)
					return false;
				total += name->size() + 1;
				string& text = image.exports.emplace_back(name->size(), '\0');
				ranges::transform(*name, text.begin(), [](std::byte value) { return static_cast<char>(to_integer<unsigned char>(value)); });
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
