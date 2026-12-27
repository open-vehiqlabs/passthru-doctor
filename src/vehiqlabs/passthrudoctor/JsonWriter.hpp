#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vehiqlabs::passthrudoctor {
	class JsonWriter final {
	public:
		JsonWriter& BeginObject(std::string_view key = {});
		JsonWriter& BeginArray(std::string_view key = {});
		JsonWriter& End();
		JsonWriter& Text(std::string_view key, std::string_view value);
		JsonWriter& Number(std::string_view key, std::uint64_t value);
		JsonWriter& Boolean(std::string_view key, bool value);
		JsonWriter& Null(std::string_view key);

		[[nodiscard]] std::string Finish();

	private:
		void Open(std::string_view key);

		std::string _out;
		std::vector<bool> _emptyLevels;
		std::vector<char> _closers;
	};
}
