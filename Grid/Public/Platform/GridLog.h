#pragma once
#include "Platform/GridTypes.h"
#include <cstdarg>

// Log sink of Grid.dll. The library is silent by default; a host installs a sink to receive the messages.
// Battlefield's FBattlefieldLog uses this same sink (it keeps none of its own), so a host sets it once and gets the
// messages of both DLLs.

enum class ELogVerbosity : uint8
{
	Log = 0,
	Warning,
	Error
};

using FLogSink = void (*)(ELogVerbosity verbosity, const char* message);

class GRID_API FGridLog
{
public:
	// Pass nullptr to go back to silent mode.
	static void SetSink(FLogSink sink);
	static FLogSink GetSink();

	// printf style formatting; no-op if no sink is installed.
	static void Write(ELogVerbosity verbosity, const char* format, ...);
	// Same as Write, for callers that already hold a va_list (FBattlefieldLog::Write).
	static void WriteV(ELogVerbosity verbosity, const char* format, va_list args);
};
