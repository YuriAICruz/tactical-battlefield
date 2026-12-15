#include "Framework/AutomationShim.h"
#include "Core/Grid.h"
#include "Core/GridEntity.h"
#include "Platform/BattlefieldLog.h"
#include "Tests/TestsHelper.h"

#define LOG_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Log." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

namespace
{
	int gCalls = 0;
	ELogVerbosity gVerbosity = ELogVerbosity::Log;
	std::string gMessage;

	void CaptureSink(ELogVerbosity verbosity, const char* message)
	{
		++gCalls;
		gVerbosity = verbosity;
		gMessage = message;
	}
}

LOG_TEST(SinkIsSharedWithGridTest)

bool SinkIsSharedWithGridTest::RunTest(const FString& Parameters)
{
	// Grid.dll logs through FGridLog; FBattlefieldLog::SetSink must reach it, and both must report the same sink.
	const FLogSink previous = FBattlefieldLog::GetSink();
	FBattlefieldLog::SetSink(&CaptureSink);
	gCalls = 0;

	TestTrue(TEXT("Grid sees the sink"), FGridLog::GetSink() == &CaptureSink);
	TestTrue(TEXT("Battlefield reports it"), FBattlefieldLog::GetSink() == &CaptureSink);

	FGrid grid = TestsHelper::CreateTestGrid();
	FGridEntity entity(1);
	TestFalse(TEXT("The move is refused"), grid.MoveUnitToTile({99, 99}, &entity));
	TestEqual(TEXT("The grid's error reached the Battlefield sink"), gCalls, 1);
	TestTrue(TEXT("As an error"), gVerbosity == ELogVerbosity::Error);
	TestTrue(TEXT("With the grid's text"), gMessage.find("invalid coord") != std::string::npos);

	BF_LOG(Warning, "battlefield says %d", 5);
	TestEqual(TEXT("A Battlefield message arrives too"), gCalls, 2);
	TestTrue(TEXT("As a warning"), gVerbosity == ELogVerbosity::Warning);
	TestEqual(TEXT("Formatted"), gMessage, std::string("battlefield says 5"));

	FGridLog::SetSink(nullptr);
	TestTrue(TEXT("Setting the grid sink changes the Battlefield one"), FBattlefieldLog::GetSink() == nullptr);
	BF_LOG(Error, "nobody listens");
	TestEqual(TEXT("Silent again"), gCalls, 2);

	FBattlefieldLog::SetSink(previous);
	return true;
}
