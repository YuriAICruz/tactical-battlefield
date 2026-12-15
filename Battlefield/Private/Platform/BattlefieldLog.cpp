#include "Platform/BattlefieldLog.h"
#include <cstdarg>

// The sink lives in Grid.dll (FGridLog): one sink serves both DLLs, so there is nothing to keep in sync.

void FBattlefieldLog::SetSink(FLogSink sink)
{
	FGridLog::SetSink(sink);
}

FLogSink FBattlefieldLog::GetSink()
{
	return FGridLog::GetSink();
}

void FBattlefieldLog::Write(ELogVerbosity verbosity, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	FGridLog::WriteV(verbosity, format, args);
	va_end(args);
}
