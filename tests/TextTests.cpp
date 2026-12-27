#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/Text.hpp"

#include <string>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		const Test convertsText{"text: converts between UTF-16 and UTF-8", [] {
									expect(utf8(L"").empty());
									expect(utf8(L"Acme \u00c4") == "Acme \xc3\x84");
									expect(wide("").empty());
									expect(wide("Acme \xc3\x84") == L"Acme \u00c4");
								}};

		const Test escapesText{"text: escapes bytes, JSON and terminal controls", [] {
								   expect(printable("ab\\\x01\xff") == R"(ab\x5c\x01\xff)");
								   expect(hex32(0xC0000005) == "0xc0000005");
								   expect(jsonString("a\"\\\n") == R"("a\"\\\u000a")");
								   expect(terminalSafe("a\x1b[31mb\n\x7f") == "a?[31mb\n?");
								   expect(terminalSafe("\xc2\x9b\xc2\xa0\xc2") == "??\xc2\xa0\xc2");
								   expect(terminalSafe("a\xe2\x80\xaa\xe2\x80\xae"
													   "b\xe2\x81\xa6\xe2\x81\xa9"
													   "c") == "a??????b??????c");
								   expect(terminalSafe("\xe2\x80\xa9\xe2\x80\xaf\xe2\x81\xa5\xe2\x81\xaa\xe2\x82\xac") ==
										  "\xe2\x80\xa9\xe2\x80\xaf\xe2\x81\xa5\xe2\x81\xaa\xe2\x82\xac");
								   for (const char control : {'\x1b', '\x1c', '\x1d', '\x1e', '\x1f'})
									   expect(jsonString(string(1, control)) == "\"\\u00" + hexBytes(string(1, control)) + "\"");
								   expect(jsonString("\xc2\x85\xc2\xa0") == "\"\\u0085\xc2\xa0\"" && jsonString("\x7f") == "\"\x7f\"");
								   expect(hexBytes(string("\x00\xab", 2)) == "00ab" && joinList(vector<string>{"a", "b"}) == "a, b" &&
										  joinList({}).empty());
							   }};

		const Test comparesText{"text: compares without case", [] {
									expect(sameText(L"Acme", L"aCME"));
									expect(!sameText(L"Acme", L"Acne"));
								}};
	}
}
