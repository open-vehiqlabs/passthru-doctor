#include "Check.hpp"
#include "Support.hpp"

#include "vehiqlabs/passthrudoctor/Application.hpp"
#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

#include <string>
#include <vector>

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		constexpr wstring_view helperFolder = L"C:\\Tools";

		class RecordingProber final : public probe::Prober {
		public:
			explicit RecordingProber(vector<wstring>& helpers) : _helpers(&helpers)
			{
			}

			[[nodiscard]] probe::RunOutcome Run(wstring_view helper, wstring_view, uint32_t) const override
			{
				_helpers->emplace_back(helper);
				return probe::RunResult{false, 0, probe::record(probe::doneRecord)};
			}

		private:
			vector<wstring>* _helpers;
		};

		struct Run final {
			CommandOutput output;
			vector<wstring> helpers;
		};

		Run ran(const FakeRegistry& source, const Options& chosen, const OsInfo& os = x64Os())
		{
			Run result;
			const FixedVerifier verifier;
			const RecordingProber prober(result.helpers);
			result.output = runApplication(chosen, Environment{systemApi(), source, verifier, prober, os, wstring(helperFolder)});
			return result;
		}

		void add(FakeRegistry& source, wstring_view key, wstring_view library, RegistryView view)
		{
			for (const RegistryValue& value : device(key, library, view).values)
				source.Set(view, devicePath(key), value);
		}

		Options opening(vector<wstring> names, bool opensAll = false)
		{
			Options chosen;
			chosen.open = std::move(names);
			chosen.opensAll = opensAll;
			return chosen;
		}

		const Test answersHelp{"application: prints help and version", [] {
								   Options chosen;
								   chosen.wantsHelp = true;
								   const Run help = ran(FakeRegistry{}, chosen);
								   expect(help.output.exitCode == exitClean && contains(help.output.text, "Usage: passthru-doctor"));
								   chosen.wantsHelp = false;
								   chosen.wantsVersion = true;
								   expect(ran(FakeRegistry{}, chosen).output.text.starts_with("PassThru Doctor "));
							   }};

		const Test reportsRegistrations{
			"application: reports the registrations of both views", [] {
				const Run none = ran(FakeRegistry{}, Options{});
				expect(none.output.exitCode == exitErrors && contains(none.output.text, "No pass-thru driver is registered"));
				FakeRegistry source;
				add(source, L"Acme - One", fake(L"ok"), nativeView());
				const Run good = ran(source, Options{});
				expect(good.output.exitCode == exitClean && contains(good.output.text, "Registration 1 of 1: Acme - One") && good.helpers.empty());
				Options json;
				json.wantsJson = true;
				expect(ran(source, json).output.text.starts_with('{'));
				add(source, L"Old - Two", fake(L"ok"), otherView());
				const OsInfo x86{IMAGE_FILE_MACHINE_I386, false, L"C:\\Windows"};
				expect(contains(ran(source, Options{}, x86).output.text, "Registration 1 of 1: Old - Two") == (otherView() == RegistryView::BITS_32));
			}};

		// SAE J2534:2002 7.2
		const Test checksDevices{
			"application: checks the devices it is asked to check", [] {
				FakeRegistry source;
				add(source, L"Acme - One", fake(L"ok"), nativeView());
				add(source, L"Acme - Missing", scratchFile(L"absent.dll"), nativeView());
				add(source, L"Acme - Relative", L"acme32.dll", nativeView());
				add(source, L"Acme - Arm", written(L"arm.dll", peSpec(IMAGE_FILE_MACHINE_ARM64, true, exports0404())), RegistryView::BITS_64);
				source.SetText(RegistryView::BITS_32, wstring(j2534::supportKey0202) + L"\\Acme", L"Name", L"Acme Corp");
				source.SetText(RegistryView::BITS_32, wstring(j2534::supportKey0202) + LR"(\Acme\Devices\Acme - One)", L"FunctionLibrary", fake(L"0202"));
				const Run one = ran(source, opening({L"acme - one"}));
				expect(one.helpers == vector<wstring>{wstring(helperFolder) + L"\\" + wstring(helperName(nativeMachine()))});
				expect(contains(one.output.text, "Device check:  completed") && contains(one.output.text, "API 02.02 has no PassThruOpen"));
				const Run unknown = ran(source, opening({L"Nobody - Zero"}));
				expect(unknown.output.exitCode == exitErrors && contains(unknown.output.text, R"(No registration is named "Nobody - Zero")"));
				const Run all = ran(source, opening({L"Acme - One"}, true));
				expect(all.helpers.size() == 1 && contains(all.output.text, "needs a driver DLL that PassThru Doctor can read"));
				expect(contains(all.output.text, "has no helper for ARM64 drivers"));
			}};

		const Test checksPrograms{"application: tells whether a program can use the drivers", [] {
									  FakeRegistry source;
									  add(source, L"Acme - One", fake(L"ok"), nativeView());
									  Options chosen;
									  chosen.program = written(L"oem.exe", peSpec(nativeMachine(), false));
									  expect(contains(ran(source, chosen).output.text, "program and can use: Acme - One"));
								  }};
	}
}
