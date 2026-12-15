#pragma once
#include "Platform/GridTypes.h"

// Log sink of Grid.dll. The library is silent by default; a host installs a sink to receive the messages.
// Battlefield's FBattlefieldLog::SetSink forwards to this sink, so a Battlefield host gets grid messages too.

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
};

#define GRID_LOG(Verbosity, ...) FGridLog::Write(ELogVerbosity::Verbosity, __VA_ARGS__)
