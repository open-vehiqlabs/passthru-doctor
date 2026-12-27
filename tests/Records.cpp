#include "Records.hpp"

#include "vehiqlabs/passthrudoctor/probe/Protocol.hpp"

using namespace std;
using namespace vehiqlabs::passthrudoctor::probe;

namespace tests {
	string called(string_view function, string_view code)
	{
		return record(callRecord, function) + record(returnRecord, function, code);
	}

	string completeRun(string_view millivolts, string_view api)
	{
		return called("PassThruOpen", "0") + called("PassThruReadVersion", "0") + record(versionsRecord, hex("2.1"), hex("1.0.7"), hex(api)) +
			   called("PassThruIoctl", "0") + record(batteryRecord, millivolts) + called("PassThruClose", "0") + record(doneRecord);
	}

	string failedOpen(string_view code, string_view lastError)
	{
		return called("PassThruOpen", code) + record(lastErrorRecord, hex(lastError)) + record(doneRecord);
	}

	string failedLoad(string_view error)
	{
		return record(loadFailedRecord, error) + record(doneRecord);
	}

	string missingFunction(string_view name)
	{
		return record(missingRecord, name) + record(doneRecord);
	}
}
