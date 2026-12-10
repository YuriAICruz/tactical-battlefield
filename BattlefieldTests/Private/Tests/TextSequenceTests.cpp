#include "Framework/AutomationShim.h"
#include "Core/TextSequence.h"

static FTextPage MakePage(const FName& id)
{
	FTextPage page;
	page.textId = id;
	return page;
}

static void AddThreePages(FTextSequence& seq)
{
	seq.AddPage(MakePage("p0"));
	seq.AddPage(MakePage("p1"));
	seq.AddPage(MakePage("p2"));
}

#define TEXT_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Text." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

TEXT_TEST(TextAdvancesThroughPagesInOrderTest)

bool TextAdvancesThroughPagesInOrderTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	std::vector<FName> ids;
	std::vector<int32> indices;
	seq.OnPageShown = [&](const FTextPage& page, int32 index)
	{
		ids.push_back(page.textId);
		indices.push_back(index);
	};
	AddThreePages(seq);

	TestEqual(TEXT("Not started"), seq.GetState(), ETextSequenceState::NotStarted);
	TestEqual(TEXT("Index -1 before start"), seq.GetPageIndex(), -1);
	TestNull(TEXT("No page before start"), seq.GetCurrentPage());

	TestTrue(TEXT("Start"), seq.Start());
	TestTrue(TEXT("Advance 1"), seq.Advance());
	TestTrue(TEXT("Advance 2"), seq.Advance());

	TestEqual(TEXT("Three pages shown"), static_cast<int32>(ids.size()), 3);
	if (ids.size() == 3)
	{
		TestEqual(TEXT("Page 0"), ids[0], FName("p0"));
		TestEqual(TEXT("Page 1"), ids[1], FName("p1"));
		TestEqual(TEXT("Page 2"), ids[2], FName("p2"));
		TestEqual(TEXT("Index 0"), indices[0], 0);
		TestEqual(TEXT("Index 1"), indices[1], 1);
		TestEqual(TEXT("Index 2"), indices[2], 2);
	}
	TestEqual(TEXT("Still showing on last page"), seq.GetState(), ETextSequenceState::Showing);
	TestEqual(TEXT("Page index is 2"), seq.GetPageIndex(), 2);
	return true;
}

TEXT_TEST(TextKeepsParamsAndPageCountTest)

bool TextKeepsParamsAndPageCountTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	FTextPage page = MakePage("intro");
	page.params["bg"] = 7;
	TestTrue(TEXT("AddPage"), seq.AddPage(page));
	page.params["bg"] = 99; // the sequence holds a copy
	TestEqual(TEXT("Page count"), seq.GetPageCount(), 1);

	seq.Start();
	const FTextPage* current = seq.GetCurrentPage();
	TestNotNull(TEXT("Current page"), current);
	if (current)
	{
		TestEqual(TEXT("Id"), current->textId, FName("intro"));
		TestEqual(TEXT("Param copied at AddPage"), current->params.at("bg"), 7);
	}
	return true;
}

TEXT_TEST(TextAdvanceOnLastPageFinishesOnceTest)

bool TextAdvanceOnLastPageFinishesOnceTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	int32 finished = 0;
	ETextSequenceState stateInCallback = ETextSequenceState::NotStarted;
	seq.OnFinished = [&]()
	{
		++finished;
		stateInCallback = seq.GetState();
	};
	AddThreePages(seq);
	seq.Start();
	seq.Advance();
	seq.Advance();
	TestEqual(TEXT("Not finished on last page"), finished, 0);

	TestTrue(TEXT("Final advance"), seq.Advance());
	TestEqual(TEXT("OnFinished fired once"), finished, 1);
	TestEqual(TEXT("State already Finished in callback"), stateInCallback, ETextSequenceState::Finished);
	TestEqual(TEXT("State"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("Index -1"), seq.GetPageIndex(), -1);
	TestNull(TEXT("No current page"), seq.GetCurrentPage());

	TestFalse(TEXT("Advance after finish"), seq.Advance());
	TestEqual(TEXT("Still once"), finished, 1);
	return true;
}

TEXT_TEST(TextSkipFromMiddleFinishesTest)

bool TextSkipFromMiddleFinishesTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	int32 finished = 0;
	int32 shown = 0;
	seq.OnFinished = [&]() { ++finished; };
	seq.OnPageShown = [&](const FTextPage&, int32) { ++shown; };
	AddThreePages(seq);
	seq.Start();
	seq.Advance();

	TestTrue(TEXT("Skip"), seq.Skip());
	TestEqual(TEXT("State"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestEqual(TEXT("No page shown by skip"), shown, 2);
	TestFalse(TEXT("Skip again"), seq.Skip());
	TestEqual(TEXT("Still once"), finished, 1);
	return true;
}

TEXT_TEST(TextRejectsInvalidSetupTest)

bool TextRejectsInvalidSetupTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	TestFalse(TEXT("Empty textId rejected"), seq.AddPage(FTextPage()));
	TestEqual(TEXT("Nothing stored"), seq.GetPageCount(), 0);
	TestFalse(TEXT("Start on empty"), seq.Start());
	TestEqual(TEXT("Still NotStarted"), seq.GetState(), ETextSequenceState::NotStarted);

	TestTrue(TEXT("Valid page"), seq.AddPage(MakePage("a")));
	TestTrue(TEXT("Start"), seq.Start());
	TestFalse(TEXT("Start twice"), seq.Start());
	TestFalse(TEXT("AddPage after start"), seq.AddPage(MakePage("b")));
	TestEqual(TEXT("Count unchanged"), seq.GetPageCount(), 1);
	return true;
}

TEXT_TEST(TextAdvanceSkipOutsideShowingChangeNothingTest)

bool TextAdvanceSkipOutsideShowingChangeNothingTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	int32 events = 0;
	seq.OnPageShown = [&](const FTextPage&, int32) { ++events; };
	seq.OnFinished = [&]() { ++events; };
	AddThreePages(seq);

	TestFalse(TEXT("Advance before start"), seq.Advance());
	TestFalse(TEXT("Skip before start"), seq.Skip());
	TestEqual(TEXT("NotStarted"), seq.GetState(), ETextSequenceState::NotStarted);
	TestEqual(TEXT("No events"), events, 0);

	seq.Start();
	seq.Skip();
	const int32 before = events;
	TestFalse(TEXT("Advance after finish"), seq.Advance());
	TestFalse(TEXT("Skip after finish"), seq.Skip());
	TestEqual(TEXT("Finished"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("No events after finish"), events, before);
	return true;
}

TEXT_TEST(TextAdvanceInsideCallbackIsQueuedTest)

bool TextAdvanceInsideCallbackIsQueuedTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	std::vector<int32> order; // +index when entering a callback, -index-100 when leaving it
	bool advancedOnce = false;
	seq.OnPageShown = [&](const FTextPage&, int32 index)
	{
		order.push_back(index);
		if (!advancedOnce)
		{
			advancedOnce = true;
			TestTrue(TEXT("Queued call accepted"), seq.Advance());
			TestEqual(TEXT("Not run yet: still on page 0"), seq.GetPageIndex(), 0);
		}
		order.push_back(-100 - index);
	};
	AddThreePages(seq);

	seq.Start();
	TestEqual(TEXT("Queued advance ran after callback returned"), seq.GetPageIndex(), 1);
	TestEqual(TEXT("Callback sequence"), static_cast<int32>(order.size()), 4);
	if (order.size() == 4)
	{
		TestEqual(TEXT("enter 0"), order[0], 0);
		TestEqual(TEXT("leave 0 before page 1 shown"), order[1], -100);
		TestEqual(TEXT("enter 1"), order[2], 1);
		TestEqual(TEXT("leave 1"), order[3], -101);
	}
	return true;
}

TEXT_TEST(TextSkipInsideFinishedAndPageCallbacksTest)

bool TextSkipInsideFinishedAndPageCallbacksTest::RunTest(const FString& Parameters)
{
	// Skip queued from OnPageShown ends the sequence once, and Advance from OnFinished is rejected.
	FTextSequence seq;
	int32 finished = 0;
	bool advanceInFinished = true;
	seq.OnPageShown = [&](const FTextPage&, int32 index)
	{
		if (index == 1)
		{
			seq.Skip();
			seq.Advance(); // queued behind the skip, ignored once finished
		}
	};
	seq.OnFinished = [&]()
	{
		++finished;
		advanceInFinished = seq.Advance();
	};
	AddThreePages(seq);
	seq.Start();
	seq.Advance();

	TestEqual(TEXT("Finished"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestFalse(TEXT("Advance inside OnFinished rejected"), advanceInFinished);
	return true;
}

TEXT_TEST(TextAdvanceInsideLastPageCallbackFinishesTest)

bool TextAdvanceInsideLastPageCallbackFinishesTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	int32 finished = 0;
	seq.OnPageShown = [&](const FTextPage&, int32) { seq.Advance(); }; // auto-advance client
	seq.OnFinished = [&]() { ++finished; };
	AddThreePages(seq);

	TestTrue(TEXT("Start"), seq.Start());
	TestEqual(TEXT("Ran through every page"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	return true;
}

TEXT_TEST(TextResetAllowsSecondRunTest)

bool TextResetAllowsSecondRunTest::RunTest(const FString& Parameters)
{
	FTextSequence seq;
	int32 shown = 0;
	int32 finished = 0;
	seq.OnPageShown = [&](const FTextPage&, int32) { ++shown; };
	seq.OnFinished = [&]() { ++finished; };
	AddThreePages(seq);

	seq.Start();
	seq.Skip();
	TestEqual(TEXT("First run finished"), seq.GetState(), ETextSequenceState::Finished);

	seq.Reset();
	TestEqual(TEXT("Reset to NotStarted"), seq.GetState(), ETextSequenceState::NotStarted);
	TestEqual(TEXT("Pages kept"), seq.GetPageCount(), 3);
	TestEqual(TEXT("Index -1"), seq.GetPageIndex(), -1);

	TestTrue(TEXT("Second Start"), seq.Start());
	TestEqual(TEXT("Back on page 0"), seq.GetPageIndex(), 0);
	TestTrue(TEXT("Advance"), seq.Advance());
	TestTrue(TEXT("Advance"), seq.Advance());
	TestTrue(TEXT("Advance to finish"), seq.Advance());
	TestEqual(TEXT("Second run finished"), seq.GetState(), ETextSequenceState::Finished);
	TestEqual(TEXT("Pages shown over both runs"), shown, 4);
	TestEqual(TEXT("OnFinished per run"), finished, 2);

	// Reset also works in the middle of a run.
	seq.Reset();
	seq.Start();
	seq.Advance();
	seq.Reset();
	TestEqual(TEXT("Mid-run reset: NotStarted"), seq.GetState(), ETextSequenceState::NotStarted);
	TestEqual(TEXT("Mid-run reset: index -1"), seq.GetPageIndex(), -1);
	TestNull(TEXT("Mid-run reset: no current page"), seq.GetCurrentPage());
	return true;
}
