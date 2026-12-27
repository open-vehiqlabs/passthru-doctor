#include "Standard.hpp"

using namespace std;

namespace tests {
	// SAE J2534-1:2004 9.2.2.1
	vector<string> exports0404()
	{
		return {"PassThruOpen",
				"PassThruClose",
				"PassThruConnect",
				"PassThruDisconnect",
				"PassThruReadMsgs",
				"PassThruWriteMsgs",
				"PassThruStartPeriodicMsg",
				"PassThruStopPeriodicMsg",
				"PassThruStartMsgFilter",
				"PassThruStopMsgFilter",
				"PassThruSetProgrammingVoltage",
				"PassThruReadVersion",
				"PassThruGetLastError",
				"PassThruIoctl"};
	}

	// SAE J2534:2002 9.2.2.1
	vector<string> exports0202()
	{
		return {"PassThruConnect",		  "PassThruDisconnect",		  "PassThruReadMsgs",
				"PassThruWriteMsgs",	  "PassThruStartPeriodicMsg", "PassThruStopPeriodicMsg",
				"PassThruStartMsgFilter", "PassThruStopMsgFilter",	  "PassThruSetProgrammingVoltage",
				"PassThruReadVersion",	  "PassThruGetLastError",	  "PassThruIoctl"};
	}

}
