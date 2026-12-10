#include "Framework/AutomationShim.h"
#include "Core/Conversation.h"

static FConversationLine MakeLine(const FName& id, const FName& next = FName())
{
	FConversationLine line;
	line.id = id;
	line.speakerId = "captain";
	line.textId = "text_" + id;
	line.next = next;
	return line;
}

static FConversationChoice MakeChoice(const FName& textId, const FName& next,
	const FName& attribute = FName(), int32 value = 0)
{
	FConversationChoice choice;
	choice.textId = textId;
	choice.next = next;
	choice.attribute = attribute;
	choice.value = value;
	return choice;
}

// hello -> offer (choices: 0 -> answer with trust=1, 1 -> end with rude=5) -> answer
static void AddOfferGraph(FConversation& conv)
{
	conv.AddLine(MakeLine("hello"));
	FConversationLine offer = MakeLine("offer");
	offer.choices.push_back(MakeChoice("accept", "answer", "trust", 1));
	offer.choices.push_back(MakeChoice("refuse", "", "rude", 5));
	conv.AddLine(offer);
	conv.AddLine(MakeLine("answer"));
}

static void RecordShown(FConversation& conv, std::vector<FName>& shown)
{
	conv.OnLineShown = [&shown](const FConversationLine& line) { shown.push_back(line.id); };
}

#define CONV_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Conversation." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

CONV_TEST(ConversationLinearAdvancesInListOrderAndFinishesTest)

bool ConversationLinearAdvancesInListOrderAndFinishesTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	int32 finished = 0;
	EConversationState stateInCallback = EConversationState::NotStarted;
	conv.OnFinished = [&]() { ++finished; stateInCallback = conv.GetState(); };
	conv.AddLine(MakeLine("a"));
	conv.AddLine(MakeLine("b"));
	conv.AddLine(MakeLine("c"));

	TestEqual(TEXT("Not started"), conv.GetState(), EConversationState::NotStarted);
	TestNull(TEXT("No line before start"), conv.GetCurrentLine());
	TestEqual(TEXT("Line count"), conv.GetLineCount(), 3);

	TestTrue(TEXT("Start"), conv.Start());
	TestTrue(TEXT("Advance 1"), conv.Advance());
	TestTrue(TEXT("Advance 2"), conv.Advance());
	TestEqual(TEXT("Three lines shown"), static_cast<int32>(shown.size()), 3);
	if (shown.size() == 3)
	{
		TestEqual(TEXT("First"), shown[0], FName("a"));
		TestEqual(TEXT("Second"), shown[1], FName("b"));
		TestEqual(TEXT("Third"), shown[2], FName("c"));
	}
	TestEqual(TEXT("Showing last line"), conv.GetState(), EConversationState::Showing);
	TestEqual(TEXT("Not finished yet"), finished, 0);

	TestTrue(TEXT("Advance past last"), conv.Advance());
	TestEqual(TEXT("Finished"), conv.GetState(), EConversationState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestEqual(TEXT("State already Finished inside OnFinished"), stateInCallback, EConversationState::Finished);
	TestNull(TEXT("No current line"), conv.GetCurrentLine());
	TestFalse(TEXT("Advance after finish"), conv.Advance());
	TestEqual(TEXT("Still once"), finished, 1);
	return true;
}

CONV_TEST(ConversationLineCarriesSpeakerTextAndParamsTest)

bool ConversationLineCarriesSpeakerTextAndParamsTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	FConversationLine line = MakeLine("hello");
	line.speakerId = "knight";
	line.params["mood"] = 3;
	TestTrue(TEXT("AddLine"), conv.AddLine(line));
	line.params["mood"] = 99; // the conversation holds a copy

	conv.Start();
	const FConversationLine* current = conv.GetCurrentLine();
	TestNotNull(TEXT("Current line"), current);
	if (current)
	{
		TestEqual(TEXT("Id"), current->id, FName("hello"));
		TestEqual(TEXT("Speaker"), current->speakerId, FName("knight"));
		TestEqual(TEXT("Text"), current->textId, FName("text_hello"));
		TestEqual(TEXT("Param copied at AddLine"), current->params.at("mood"), 3);
	}
	return true;
}

CONV_TEST(ConversationExplicitNextSkipsALineTest)

bool ConversationExplicitNextSkipsALineTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	conv.AddLine(MakeLine("a", "c"));
	conv.AddLine(MakeLine("b"));
	conv.AddLine(MakeLine("c"));
	conv.Start();
	conv.Advance();
	TestEqual(TEXT("Two lines shown"), static_cast<int32>(shown.size()), 2);
	if (shown.size() == 2)
	{
		TestEqual(TEXT("a then c"), shown[1], FName("c"));
	}
	return true;
}

CONV_TEST(ConversationChooseFollowsBranchAndRecordsAttributeTest)

bool ConversationChooseFollowsBranchAndRecordsAttributeTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	FName choiceLine;
	int32 choiceIndex = -1;
	int32 choiceCalls = 0;
	std::map<FName, int32> resultInCallback;
	EConversationState stateInCallback = EConversationState::NotStarted;
	conv.OnChoiceMade = [&](const FConversationLine& line, int32 index)
	{
		++choiceCalls;
		choiceLine = line.id;
		choiceIndex = index;
		resultInCallback = conv.GetResult();
		stateInCallback = conv.GetState();
	};
	AddOfferGraph(conv);

	conv.Start();
	conv.Advance(); // hello -> offer
	TestTrue(TEXT("Result empty before a choice"), conv.GetResult().empty());
	TestTrue(TEXT("Choose 0"), conv.Choose(0));

	TestEqual(TEXT("OnChoiceMade once"), choiceCalls, 1);
	TestEqual(TEXT("OnChoiceMade line"), choiceLine, FName("offer"));
	TestEqual(TEXT("OnChoiceMade index"), choiceIndex, 0);
	TestEqual(TEXT("State updated before callback"), stateInCallback, EConversationState::Showing);
	TestEqual(TEXT("Result updated before callback"), resultInCallback.count("trust"), static_cast<size_t>(1));
	TestEqual(TEXT("Branch shown"), shown.back(), FName("answer"));
	TestEqual(TEXT("Current is branch"), conv.GetCurrentLine()->id, FName("answer"));
	TestEqual(TEXT("Attribute recorded"), conv.GetResult().at("trust"), 1);
	TestEqual(TEXT("Only the chosen attribute"), static_cast<int32>(conv.GetResult().size()), 1);
	return true;
}

CONV_TEST(ConversationChoiceWithEmptyNextEndsTest)

bool ConversationChoiceWithEmptyNextEndsTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<std::string> order;
	conv.OnChoiceMade = [&](const FConversationLine&, int32) { order.push_back("choice"); };
	conv.OnLineShown = [&](const FConversationLine&) { order.push_back("line"); };
	conv.OnFinished = [&]() { order.push_back("finished"); };
	AddOfferGraph(conv);

	conv.Start();
	conv.Advance();
	TestTrue(TEXT("Choose ending choice"), conv.Choose(1));
	TestEqual(TEXT("Finished"), conv.GetState(), EConversationState::Finished);
	TestEqual(TEXT("Attribute of ending choice recorded"), conv.GetResult().at("rude"), 5);
	TestNull(TEXT("No current line"), conv.GetCurrentLine());
	// start: line(hello), advance: line(offer), choose: choice then finished (the following "answer" is not shown)
	const std::vector<std::string> expected = { "line", "line", "choice", "finished" };
	TestTrue(TEXT("Callback order"), order == expected);
	return true;
}

CONV_TEST(ConversationRejectedStepsChangeNothingTest)

bool ConversationRejectedStepsChangeNothingTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	int32 shownCount = 0;
	int32 choiceCalls = 0;
	int32 finished = 0;
	conv.OnLineShown = [&](const FConversationLine&) { ++shownCount; };
	conv.OnChoiceMade = [&](const FConversationLine&, int32) { ++choiceCalls; };
	conv.OnFinished = [&]() { ++finished; };
	AddOfferGraph(conv);

	TestFalse(TEXT("Advance before start"), conv.Advance());
	TestFalse(TEXT("Choose before start"), conv.Choose(0));
	TestFalse(TEXT("Skip before start"), conv.Skip());
	TestEqual(TEXT("Still not started"), conv.GetState(), EConversationState::NotStarted);

	conv.Start(); // hello: plain line
	TestFalse(TEXT("Choose on a plain line"), conv.Choose(0));
	TestEqual(TEXT("Still on hello"), conv.GetCurrentLine()->id, FName("hello"));

	conv.Advance(); // offer: choices
	TestFalse(TEXT("Advance on a choice line"), conv.Advance());
	TestFalse(TEXT("Choose index too high"), conv.Choose(2));
	TestFalse(TEXT("Choose negative index"), conv.Choose(-1));
	TestEqual(TEXT("Still on offer"), conv.GetCurrentLine()->id, FName("offer"));
	TestTrue(TEXT("Nothing recorded"), conv.GetResult().empty());
	TestEqual(TEXT("No choice callback"), choiceCalls, 0);
	TestEqual(TEXT("Only hello and offer shown"), shownCount, 2);
	TestEqual(TEXT("Not finished"), finished, 0);
	return true;
}

CONV_TEST(ConversationAddLineValidationTest)

bool ConversationAddLineValidationTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	TestFalse(TEXT("Empty id"), conv.AddLine(MakeLine("")));
	TestTrue(TEXT("First a"), conv.AddLine(MakeLine("a")));
	TestFalse(TEXT("Duplicate id"), conv.AddLine(MakeLine("a")));
	TestEqual(TEXT("Only one line kept"), conv.GetLineCount(), 1);

	conv.Start();
	TestFalse(TEXT("AddLine after start"), conv.AddLine(MakeLine("b")));
	TestEqual(TEXT("Count unchanged"), conv.GetLineCount(), 1);
	return true;
}

CONV_TEST(ConversationStartRejectsEmptyStartedAndBadGraphTest)

bool ConversationStartRejectsEmptyStartedAndBadGraphTest::RunTest(const FString& Parameters)
{
	{
		FConversation empty;
		TestFalse(TEXT("Start on empty"), empty.Start());
		TestEqual(TEXT("Empty stays NotStarted"), empty.GetState(), EConversationState::NotStarted);
	}
	{
		FConversation started;
		started.AddLine(MakeLine("a"));
		TestTrue(TEXT("First start"), started.Start());
		TestFalse(TEXT("Second start"), started.Start());
	}
	{
		FConversation conv;
		int32 shown = 0;
		conv.OnLineShown = [&](const FConversationLine&) { ++shown; };
		conv.AddLine(MakeLine("a", "nowhere"));
		TestFalse(TEXT("Unknown line next"), conv.Start());
		TestEqual(TEXT("Not started"), conv.GetState(), EConversationState::NotStarted);
		TestEqual(TEXT("Nothing shown"), shown, 0);
		TestTrue(TEXT("Lines can still be added after a failed start"), conv.AddLine(MakeLine("b")));
	}
	{
		FConversation conv;
		FConversationLine line = MakeLine("a");
		line.choices.push_back(MakeChoice("ok", "a"));
		line.choices.push_back(MakeChoice("bad", "missing"));
		conv.AddLine(line);
		TestFalse(TEXT("Unknown choice next"), conv.Start());
	}
	{
		// the unknown target is in a line that is not the first one: still caught by Start
		FConversation conv;
		conv.AddLine(MakeLine("a"));
		conv.AddLine(MakeLine("b", "missing"));
		TestFalse(TEXT("Unknown next in a later line"), conv.Start());
	}
	return true;
}

CONV_TEST(ConversationSkipFinishesAndRecordsNoPendingChoiceTest)

bool ConversationSkipFinishesAndRecordsNoPendingChoiceTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	int32 finished = 0;
	int32 choiceCalls = 0;
	conv.OnFinished = [&]() { ++finished; };
	conv.OnChoiceMade = [&](const FConversationLine&, int32) { ++choiceCalls; };
	AddOfferGraph(conv);

	conv.Start();
	conv.Advance(); // on the choice line
	TestTrue(TEXT("Skip on a choice line"), conv.Skip());
	TestEqual(TEXT("Finished"), conv.GetState(), EConversationState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestEqual(TEXT("No choice made"), choiceCalls, 0);
	TestTrue(TEXT("Nothing recorded"), conv.GetResult().empty());
	TestFalse(TEXT("Skip again"), conv.Skip());
	TestFalse(TEXT("Choose after skip"), conv.Choose(0));
	TestEqual(TEXT("Still once"), finished, 1);
	return true;
}

CONV_TEST(ConversationSkipKeepsAttributesAlreadyChosenTest)

bool ConversationSkipKeepsAttributesAlreadyChosenTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	conv.AddLine(MakeLine("a"));
	FConversationLine ask = MakeLine("ask");
	ask.choices.push_back(MakeChoice("yes", "after", "trust", 2));
	conv.AddLine(ask);
	FConversationLine after = MakeLine("after");
	after.choices.push_back(MakeChoice("more", "", "more", 9));
	conv.AddLine(after);

	conv.Start();
	conv.Advance();
	conv.Choose(0); // trust = 2, now on "after"
	conv.Skip(); // "more" is the pending choice, never made
	TestEqual(TEXT("Chosen attribute kept"), conv.GetResult().at("trust"), 2);
	TestEqual(TEXT("Pending attribute not recorded"), conv.GetResult().count("more"), static_cast<size_t>(0));
	return true;
}

CONV_TEST(ConversationLoopCanBeLeftThroughAChoiceTest)

bool ConversationLoopCanBeLeftThroughAChoiceTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	FConversationLine ask = MakeLine("ask");
	ask.choices.push_back(MakeChoice("again", "ask", "asked", 1)); // loops to itself
	ask.choices.push_back(MakeChoice("leave", "bye"));
	conv.AddLine(ask);
	conv.AddLine(MakeLine("bye"));
	// a plain line looping back, too
	FConversation plain;
	plain.AddLine(MakeLine("x", "y"));
	plain.AddLine(MakeLine("y", "x"));

	TestTrue(TEXT("Start"), conv.Start());
	TestTrue(TEXT("Loop 1"), conv.Choose(0));
	TestTrue(TEXT("Loop 2"), conv.Choose(0));
	TestEqual(TEXT("Still on ask"), conv.GetCurrentLine()->id, FName("ask"));
	TestEqual(TEXT("ask shown three times"), static_cast<int32>(shown.size()), 3);
	TestTrue(TEXT("Leave"), conv.Choose(1));
	TestEqual(TEXT("Left to bye"), conv.GetCurrentLine()->id, FName("bye"));
	TestEqual(TEXT("Loop attribute recorded"), conv.GetResult().at("asked"), 1);

	TestTrue(TEXT("Plain loop starts"), plain.Start());
	for (int32 i = 0; i < 5; ++i)
	{
		TestTrue(TEXT("Plain loop advance"), plain.Advance());
	}
	TestEqual(TEXT("Plain loop still showing"), plain.GetState(), EConversationState::Showing);
	TestEqual(TEXT("Odd number of jumps lands on y"), plain.GetCurrentLine()->id, FName("y"));
	return true;
}

CONV_TEST(ConversationChoiceNextOverridesListOrderAndAttributeOverwritesTest)

bool ConversationChoiceNextOverridesListOrderAndAttributeOverwritesTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	FConversationLine ask = MakeLine("ask");
	ask.choices.push_back(MakeChoice("again", "ask", "mood", 1));
	ask.choices.push_back(MakeChoice("last", "end", "mood", 7));
	ask.choices.push_back(MakeChoice("noattr", "end")); // empty attribute: nothing recorded
	conv.AddLine(ask);
	conv.AddLine(MakeLine("skipped"));
	conv.AddLine(MakeLine("end"));

	conv.Start();
	conv.Choose(0);
	TestEqual(TEXT("First value"), conv.GetResult().at("mood"), 1);
	conv.Choose(1);
	TestEqual(TEXT("Later choice overwrites"), conv.GetResult().at("mood"), 7);
	TestEqual(TEXT("Jumped over the middle line"), conv.GetCurrentLine()->id, FName("end"));
	for (const FName& id : shown)
	{
		TestNotEqual(TEXT("Middle line never shown"), id, FName("skipped"));
	}

	FConversation other;
	FConversationLine q = MakeLine("q");
	q.choices.push_back(MakeChoice("noattr", ""));
	other.AddLine(q);
	other.Start();
	other.Choose(0);
	TestTrue(TEXT("Empty attribute records nothing"), other.GetResult().empty());
	return true;
}

CONV_TEST(ConversationCallsInsideCallbacksAreQueuedTest)

bool ConversationCallsInsideCallbacksAreQueuedTest::RunTest(const FString& Parameters)
{
	// Auto-advance on plain lines and auto-choose 0 on choice lines, all from inside OnLineShown.
	FConversation conv;
	std::vector<FName> shown;
	int32 depth = 0;
	int32 maxDepth = 0;
	bool allAccepted = true;
	conv.OnLineShown = [&](const FConversationLine& line)
	{
		++depth;
		maxDepth = std::max(maxDepth, depth);
		shown.push_back(line.id);
		// still on the line being shown while the callback runs
		if (conv.GetCurrentLine() == nullptr || conv.GetCurrentLine()->id != line.id)
		{
			allAccepted = false;
		}
		const bool accepted = line.choices.empty() ? conv.Advance() : conv.Choose(0);
		allAccepted = allAccepted && accepted;
		--depth;
	};
	int32 finished = 0;
	conv.OnFinished = [&]() { ++finished; };
	AddOfferGraph(conv);

	TestTrue(TEXT("Start"), conv.Start());
	TestTrue(TEXT("Every call inside a callback was accepted"), allAccepted);
	TestEqual(TEXT("Never nested"), maxDepth, 1);
	TestEqual(TEXT("Whole conversation ran"), static_cast<int32>(shown.size()), 3);
	if (shown.size() == 3)
	{
		TestEqual(TEXT("hello"), shown[0], FName("hello"));
		TestEqual(TEXT("offer"), shown[1], FName("offer"));
		TestEqual(TEXT("answer"), shown[2], FName("answer"));
	}
	TestEqual(TEXT("Finished"), conv.GetState(), EConversationState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestEqual(TEXT("Choice recorded"), conv.GetResult().at("trust"), 1);
	return true;
}

CONV_TEST(ConversationQueuedCallsFromChoiceAndFinishCallbacksTest)

bool ConversationQueuedCallsFromChoiceAndFinishCallbacksTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	bool skipAccepted = false;
	bool lateAccepted = true;
	int32 finished = 0;
	conv.OnChoiceMade = [&](const FConversationLine&, int32)
	{
		// queued: runs after the target line has been shown
		skipAccepted = conv.Skip();
	};
	conv.OnFinished = [&]()
	{
		++finished;
		lateAccepted = conv.Advance(); // already Finished: rejected
	};
	AddOfferGraph(conv);

	conv.Start();
	conv.Advance();
	conv.Choose(0);
	TestTrue(TEXT("Skip from OnChoiceMade accepted"), skipAccepted);
	TestEqual(TEXT("Target was still shown first"), shown.back(), FName("answer"));
	TestEqual(TEXT("Then finished by the queued Skip"), conv.GetState(), EConversationState::Finished);
	TestEqual(TEXT("OnFinished once"), finished, 1);
	TestFalse(TEXT("Advance from OnFinished rejected"), lateAccepted);
	return true;
}

CONV_TEST(ConversationResetClearsStateAndResultAndAllowsSecondRunTest)

bool ConversationResetClearsStateAndResultAndAllowsSecondRunTest::RunTest(const FString& Parameters)
{
	FConversation conv;
	std::vector<FName> shown;
	RecordShown(conv, shown);
	AddOfferGraph(conv);

	conv.Start();
	conv.Advance();
	conv.Choose(0);
	TestFalse(TEXT("Result recorded"), conv.GetResult().empty());

	conv.Reset();
	TestEqual(TEXT("NotStarted"), conv.GetState(), EConversationState::NotStarted);
	TestNull(TEXT("No line"), conv.GetCurrentLine());
	TestTrue(TEXT("Result cleared"), conv.GetResult().empty());
	TestEqual(TEXT("Lines kept"), conv.GetLineCount(), 3);
	TestFalse(TEXT("Advance after reset"), conv.Advance());

	shown.clear();
	TestTrue(TEXT("Second start"), conv.Start());
	TestEqual(TEXT("Starts from the first line again"), shown.size(), static_cast<size_t>(1));
	TestEqual(TEXT("hello"), conv.GetCurrentLine()->id, FName("hello"));

	// Reset from the middle of a run also works and AddLine is accepted again.
	conv.Reset();
	TestTrue(TEXT("AddLine after reset"), conv.AddLine(MakeLine("extra")));
	TestEqual(TEXT("Four lines"), conv.GetLineCount(), 4);
	return true;
}
