#pragma once
#include "Platform/CoreTypes.h"
#include "Platform/GridLog.h" // ELogVerbosity and FLogSink are defined by Grid.dll

// Replacement for UE_LOG(LogBattlefield, ...). The library is silent by default; a host
// application (or the test runner) can install a sink to receive the messages.

class BATTLEFIELD_API FBattlefieldLog
{
public:
	// Pass nullptr to go back to silent mode. The same sink also receives Grid.dll's messages.
	static void SetSink(FLogSink sink);
	static FLogSink GetSink();

	// printf style formatting; no-op if no sink is installed.
	static void Write(ELogVerbosity verbosity, const char* format, ...);
};

#define BF_LOG(Verbosity, ...) FBattlefieldLog::Write(ELogVerbosity::Verbosity, __VA_ARGS__)
