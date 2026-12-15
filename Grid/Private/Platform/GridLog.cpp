#include "Platform/GridLog.h"
#include <atomic>
#include <cstdarg>
#include <cstdio>

namespace
{
std::atomic<FLogSink> gSink{nullptr};
}

void FGridLog::SetSink(FLogSink sink)
{
	gSink.store(sink);
}

FLogSink FGridLog::GetSink()
{
	return gSink.load();
}

void FGridLog::Write(ELogVerbosity verbosity, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	WriteV(verbosity, format, args);
	va_end(args);
}

void FGridLog::WriteV(ELogVerbosity verbosity, const char* format, va_list args)
{
	const FLogSink sink = gSink.load();
	if (!sink)
	{
		return;
	}

	char buffer[512];
	std::vsnprintf(buffer, sizeof(buffer), format, args);

	sink(verbosity, buffer);
}
