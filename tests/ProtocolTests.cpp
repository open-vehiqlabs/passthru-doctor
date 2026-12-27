#include "Check.hpp"

#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

using namespace std;
using namespace vehiqlabs::passthrudoctor;

namespace tests {
	namespace {
		using namespace probe;

		bool malformed(string_view output)
		{
			return !parseOutput(output).has_value();
		}

		const Test writesLines{"protocol: writes records with hex text", [] {
								   expect(record(doneRecord) == "done\n");
								   expect(record(returnRecord, "PassThruOpen", "8") == "return PassThruOpen 8\n");
								   expect(hex("") == "-" && hex("A\xff") == "41ff");
							   }};

		const Test readsTrace{"protocol: reads a complete trace", [] {
								  const string output = record(callRecord, "PassThruOpen") + record(returnRecord, "PassThruOpen", "0") +
														record(callRecord, "PassThruReadVersion") + record(returnRecord, "PassThruReadVersion", "0") +
														record(versionsRecord, hex("2.1"), hex(""), hex("04.04")) + record(callRecord, "PassThruIoctl") +
														record(returnRecord, "PassThruIoctl", "7") + record(lastErrorRecord, hex("bad")) +
														record(callRecord, "PassThruClose");
								  const Trace found = *parseOutput(output + record(returnRecord, "PassThruClose", "0") + record(batteryRecord, "12600") +
																   record(doneRecord));
								  expect(found.isFinished && found.pending.empty() && found.calls.size() == 4);
								  expect(found.calls[2].code == 7 && found.calls[2].lastError == "bad");
								  expect(found.firmwareVersion == "2.1" && found.libraryVersion == "" && found.apiVersion == "04.04");
								  expect(found.batteryMillivolts == 12600U);
								  expect(parseOutput(output)->pending == "PassThruClose");
								  const Trace failed = *parseOutput(record(loadFailedRecord, "126") + record(missingRecord, "PassThruOpen"));
								  expect(failed.loadError == 126U && failed.missingFunctions == vector<string>{"PassThruOpen"});
							  }};

		const Test refusesGarbage{"protocol: refuses output it does not understand", [] {
									  expect(malformed("done"));
									  expect(malformed("\n"));
									  expect(malformed("noise from the driver\n"));
									  expect(malformed("done now\n"));
									  expect(malformed("a b c d e\n"));
									  expect(malformed("load-failed x\n"));
									  expect(malformed("load-failed\n"));
									  expect(malformed("missing \n"));
									  expect(malformed("vbatt 99999999999\n"));
									  expect(malformed("vbatt\n"));
									  expect(malformed("versions 41 4 41\n"));
									  expect(malformed("versions 41 zz 41\n"));
									  expect(malformed("versions 41 41\n"));
									  expect(malformed("call \n"));
									  expect(malformed("call PassThruOpen\ncall PassThruClose\n"));
									  expect(malformed("return PassThruOpen 0\n"));
									  expect(malformed("call PassThruOpen\nreturn PassThruClose 0\n"));
									  expect(malformed("call PassThruOpen\nreturn PassThruOpen x\n"));
									  expect(malformed("call PassThruOpen\nreturn PassThruOpen\n"));
									  expect(malformed("last-error 41\n"));
									  expect(malformed("call PassThruOpen\nreturn PassThruOpen 8\nlast-error 4\n"));
									  expect(malformed("call PassThruOpen\nreturn PassThruOpen 8\nlast-error\n"));
									  expect(malformed("versions  41 41\n"));
									  expect(malformed("load-failed \n"));
									  expect(malformed("load-failed 12x\n"));
									  expect(malformed("versions 4z 41 41\n"));
									  expect(malformed("versions 41 41 zz\n"));
									  expect(malformed("call a b\n"));
									  expect(malformed("missing a b\n"));
								  }};
	}
}
