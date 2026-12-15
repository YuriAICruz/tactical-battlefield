// FGridLog: the sink of Grid.dll.
#include "Tests/GridTestsHelper.h"

#include <string>

GRID_TEST(Log, SetAndGetSink)
{
	const FLogSink previous = FGridLog::GetSink();
	{
		FLogCapture log;
		TestTrue(TEXT("Capture sink installed"), FGridLog::GetSink() == &FLogCapture::Sink);
		FGridLog::SetSink(nullptr);
		TestTrue(TEXT("nullptr goes silent"), FGridLog::GetSink() == nullptr);
	}
	TestTrue(TEXT("Previous sink restored"), FGridLog::GetSink() == previous);
	return true;
}

GRID_TEST(Log, WriteFormatsWithVerbosity)
{
	FLogCapture log;
	FGridLog::Write(ELogVerbosity::Warning, "a %d %s", 3, "b");
	TestEqual(TEXT("One call"), FLogCapture::sCalls, 1);
	TestEqual(TEXT("printf formatting"), FLogCapture::sMessage, std::string("a 3 b"));
	TestTrue(TEXT("Warning kept"), FLogCapture::sVerbosity == ELogVerbosity::Warning);

	FGridLog::Write(ELogVerbosity::Log, "plain");
	TestTrue(TEXT("Log kept"), FLogCapture::sVerbosity == ELogVerbosity::Log);
	return true;
}

GRID_TEST(Log, NullSinkIsSilent)
{
	FLogCapture log;
	FGridLog::SetSink(nullptr);
	FGridLog::Write(ELogVerbosity::Error, "lost");
	FGridLog::SetSink(&FLogCapture::Sink);
	TestEqual(TEXT("Nothing reached the capture"), FLogCapture::sCalls, 0);
	return true;
}

GRID_TEST(Log, LongMessageIsTruncated)
{
	FLogCapture log;
	const std::string longText(1000, 'x');
	FGridLog::Write(ELogVerbosity::Log, "%s", longText.c_str());
	TestEqual(TEXT("Cut to the 512-byte buffer"), FLogCapture::sMessage.size(), size_t{511});
	return true;
}

GRID_TEST(Log, GridErrorsReachTheSink)
{
	FGrid grid = CreateGrid(4, 4);
	FGridEntity unit(1);
	FLogCapture log;
	grid.MoveUnitToTile({99, 99}, &unit);
	TestEqual(TEXT("One error"), FLogCapture::sCalls, 1);
	TestTrue(TEXT("as Error"), FLogCapture::sVerbosity == ELogVerbosity::Error);
	TestTrue(TEXT("with the coordinate"), FLogCapture::sMessage.find("invalid coord (99, 99)") != std::string::npos);
	return true;
}
