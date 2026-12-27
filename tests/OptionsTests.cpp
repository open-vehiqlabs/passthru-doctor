#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/Options.hpp"

#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		expected<Options, string> parse(vector<wstring_view> arguments)
		{
			return parseOptions(arguments);
		}

		bool refused(vector<wstring_view> arguments)
		{
			return !parseOptions(arguments).has_value();
		}

		const Test readsOptions{"options: reads every option", [] {
									const Options chosen = *parse({L"--json", L"--open", L"Acme - One", L"--open", L"Acme - Two", L"--open-all", L"--for",
																   L"C:\\oem.exe", L"--timeout", L"5", L"--version", L"--help"});
									expect(chosen.wantsJson && chosen.opensAll && chosen.wantsVersion && chosen.wantsHelp);
									expect(chosen.open == vector<wstring>{L"Acme - One", L"Acme - Two"});
									expect(chosen.program == L"C:\\oem.exe" && chosen.timeoutMs == 5000);
									expect(parse({L"-h"})->wantsHelp && parse({L"/?"})->wantsHelp);
									const Options plain = *parse({});
									expect(!plain.wantsJson && plain.timeoutMs == defaultTimeoutMs && !plain.program);
								}};

		const Test refusesOptions{"options: refuses wrong command lines", [] {
									  expect(refused({L"--fast"}));
									  expect(refused({L"--open"}));
									  expect(refused({L"--timeout", L"0"}));
									  expect(refused({L"--timeout", L"601"}));
									  expect(refused({L"--timeout", L"5s"}));
									  expect(refused({L"--timeout", L""}));
									  expect(refused({L"--for", L"a.exe", L"--for", L"b.exe"}));
								  }};

		const Test readsProbe{"options: reads the helper command line", [] {
								  const Options chosen = *parse({L"--probe", LR"(C:\Acme\acme32.dll)", L"1234"});
								  expect(chosen.isProbe && chosen.probeLibrary == LR"(C:\Acme\acme32.dll)" && chosen.probeOutput == 1234);
								  expect(refused({L"--probe", LR"(C:\Acme\acme32.dll)"}));
								  expect(refused({L"--probe", LR"(C:\Acme\acme32.dll)", L"x"}));
								  expect(contains(usage(), "--open NAME") && contains(usage(), "Exit status"));
							  }};
	}
}
