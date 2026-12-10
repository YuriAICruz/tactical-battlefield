#include "Framework/AutomationShim.h"
#include "Core/Campaign.h"
#include "Core/BattleController.h"
#include "Tests/TestsHelper.h"

static FCampaignNode MakeNode(const FName& id, ECampaignNodeKind kind = ECampaignNodeKind::Text,
	const FName& onVictory = FName(), const FName& onDefeat = FName())
{
	FCampaignNode node;
	node.id = id;
	node.kind = kind;
	node.resource = "res/" + id;
	node.onVictory = onVictory;
	node.onDefeat = onDefeat;
	return node;
}

static const char* OutcomeName(ECampaignOutcome outcome)
{
	switch (outcome)
	{
	case ECampaignOutcome::Completed: return "Completed";
	case ECampaignOutcome::Victory: return "Victory";
	case ECampaignOutcome::Defeat: return "Defeat";
	}
	return "?";
}

// Records every callback as "enter:id", "done:id:Outcome", "finished" or "failed:id", joined with spaces.
struct FEventLog
{
	std::string text;

	void Add(const std::string& entry) { text += (text.empty() ? "" : " ") + entry; }

	void Attach(FCampaign& campaign)
	{
		campaign.OnNodeEntered = [this](const FCampaignNode& node) { Add("enter:" + node.id); };
		campaign.OnNodeCompleted = [this](const FCampaignNode& node, ECampaignOutcome outcome)
		{
			Add("done:" + node.id + ":" + OutcomeName(outcome));
		};
		campaign.OnCampaignFinished = [this]() { Add("finished"); };
		campaign.OnCampaignFailed = [this](const FCampaignNode& node) { Add("failed:" + node.id); };
	}
};

// The nine-node example of the spec.
static void AddNineNodeFlow(FCampaign& campaign)
{
	campaign.AddNode(MakeNode("intro", ECampaignNodeKind::Text));
	campaign.AddNode(MakeNode("map_01", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("talk_01", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("map_02", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("map_03", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("story_2", ECampaignNodeKind::Text));
	campaign.AddNode(MakeNode("talk_02", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("talk_03", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("map_final", ECampaignNodeKind::Skirmish));
}

// Id of the current node, or "<none>": a broken campaign fails the test instead of crashing it.
static FName CurrentId(const FCampaign& campaign)
{
	const FCampaignNode* node = campaign.GetCurrentNode();
	return node ? node->id : FName("<none>");
}

static ECampaignOutcome ValidOutcomeFor(const FCampaignNode* node)
{
	return node && node->kind == ECampaignNodeKind::Skirmish ? ECampaignOutcome::Victory : ECampaignOutcome::Completed;
}

// A 1v1 battle on a fresh grid; the client forwards OnWinnerDeclared to the campaign.
static FBattleController::FBattleStartData MakeDuel()
{
	FBattleController::FBattleStartData data;
	data.units.push_back({ "", ETeams::Player, TestsHelper::kBaseCombatStats, TestsHelper::kBaseTurnResources,
		TestsHelper::kCombatWeapon, { 1, 1 } });
	data.units.push_back({ "", ETeams::Enemy, TestsHelper::kBaseCombatStats, TestsHelper::kBaseTurnResources,
		TestsHelper::kCombatWeapon, { 2, 1 } });
	return data;
}

#define CAMPAIGN_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Campaign." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

CAMPAIGN_TEST(CampaignFullNineNodeFlowFinishesTest)

bool CampaignFullNineNodeFlowFinishesTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	AddNineNodeFlow(campaign);

	TestEqual(TEXT("Not started"), campaign.GetState(), ECampaignState::NotStarted);
	TestNull(TEXT("No node before start"), campaign.GetCurrentNode());
	TestEqual(TEXT("No index before start"), campaign.GetNodeIndex(), -1);
	TestEqual(TEXT("Node count"), campaign.GetNodeCount(), 9);

	TestTrue(TEXT("Start"), campaign.Start());
	TestEqual(TEXT("In node"), campaign.GetState(), ECampaignState::InNode);
	TestEqual(TEXT("First node"), CurrentId(campaign), FName("intro"));
	TestEqual(TEXT("First index"), campaign.GetNodeIndex(), 0);
	TestEqual(TEXT("Resource copied"), campaign.GetCurrentNode()->resource, FName("res/intro"));

	std::string expected = "enter:intro";
	const char* ids[] = { "intro", "map_01", "talk_01", "map_02", "map_03", "story_2", "talk_02", "talk_03", "map_final" };
	for (int32 i = 0; i < 9; ++i)
	{
		TestEqual(TEXT("Index follows the list"), campaign.GetNodeIndex(), i);
		TestEqual(TEXT("Node id"), CurrentId(campaign), FName(ids[i]));
		const ECampaignOutcome outcome = ValidOutcomeFor(campaign.GetCurrentNode());
		TestTrue(TEXT("CompleteNode"), campaign.CompleteNode(outcome));
		expected += std::string(" done:") + ids[i] + ":" + OutcomeName(outcome);
		expected += i < 8 ? std::string(" enter:") + ids[i + 1] : std::string(" finished");
	}

	TestEqual(TEXT("Callbacks in order"), log.text, expected);
	TestEqual(TEXT("Finished"), campaign.GetState(), ECampaignState::Finished);
	TestNull(TEXT("No node after finish"), campaign.GetCurrentNode());
	TestEqual(TEXT("No index after finish"), campaign.GetNodeIndex(), -1);
	for (const char* id : ids)
	{
		TestTrue(TEXT("Every node completed"), campaign.IsNodeCompleted(id));
	}
	TestFalse(TEXT("Unknown id is not completed"), campaign.IsNodeCompleted("nope"));
	return true;
}

CAMPAIGN_TEST(CampaignDefeatWithoutRouteFailsTest)

bool CampaignDefeatWithoutRouteFailsTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("map", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("after", ECampaignNodeKind::Text));
	campaign.Start();

	TestTrue(TEXT("Defeat accepted"), campaign.CompleteNode(ECampaignOutcome::Defeat));
	TestEqual(TEXT("Failed"), campaign.GetState(), ECampaignState::Failed);
	TestEqual(TEXT("Events"), log.text, std::string("enter:map done:map:Defeat failed:map"));
	TestNull(TEXT("No current node"), campaign.GetCurrentNode());
	TestTrue(TEXT("Defeated node counts as completed"), campaign.IsNodeCompleted("map"));
	TestFalse(TEXT("Next node never entered"), campaign.IsNodeCompleted("after"));
	TestFalse(TEXT("No more calls after Failed"), campaign.CompleteNode(ECampaignOutcome::Victory));
	return true;
}

CAMPAIGN_TEST(CampaignDefeatWithRouteGoesToOnDefeatTest)

bool CampaignDefeatWithRouteGoesToOnDefeatTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("map", ECampaignNodeKind::Skirmish, "", "retreat"));
	campaign.AddNode(MakeNode("win_talk", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("retreat", ECampaignNodeKind::Text));
	campaign.Start();

	TestTrue(TEXT("Defeat accepted"), campaign.CompleteNode(ECampaignOutcome::Defeat));
	TestEqual(TEXT("Still in a node"), campaign.GetState(), ECampaignState::InNode);
	TestEqual(TEXT("Went to onDefeat"), CurrentId(campaign), FName("retreat"));
	TestEqual(TEXT("Index of the route target"), campaign.GetNodeIndex(), 2);
	TestEqual(TEXT("Events"), log.text, std::string("enter:map done:map:Defeat enter:retreat"));

	TestTrue(TEXT("Complete retreat"), campaign.CompleteNode(ECampaignOutcome::Completed));
	TestEqual(TEXT("Finished"), campaign.GetState(), ECampaignState::Finished);
	TestFalse(TEXT("Skipped node not completed"), campaign.IsNodeCompleted("win_talk"));
	return true;
}

CAMPAIGN_TEST(CampaignOnVictoryBranchSkipsNodeTest)

bool CampaignOnVictoryBranchSkipsNodeTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("map", ECampaignNodeKind::Skirmish, "epilogue"));
	campaign.AddNode(MakeNode("skipped", ECampaignNodeKind::Text));
	campaign.AddNode(MakeNode("epilogue", ECampaignNodeKind::Text));
	campaign.Start();

	TestTrue(TEXT("Victory"), campaign.CompleteNode(ECampaignOutcome::Victory));
	TestEqual(TEXT("Skipped the middle node"), CurrentId(campaign), FName("epilogue"));
	TestEqual(TEXT("Events"), log.text, std::string("enter:map done:map:Victory enter:epilogue"));
	TestFalse(TEXT("Skipped node never completed"), campaign.IsNodeCompleted("skipped"));
	return true;
}

CAMPAIGN_TEST(CampaignOnVictoryAlsoAppliesToCompletedTest)

bool CampaignOnVictoryAlsoAppliesToCompletedTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("intro", ECampaignNodeKind::Text, "last"));
	campaign.AddNode(MakeNode("middle", ECampaignNodeKind::Text));
	campaign.AddNode(MakeNode("last", ECampaignNodeKind::Custom));
	campaign.Start();

	TestTrue(TEXT("Completed"), campaign.CompleteNode(ECampaignOutcome::Completed));
	TestEqual(TEXT("Completed follows onVictory"), CurrentId(campaign), FName("last"));
	return true;
}

CAMPAIGN_TEST(CampaignInvalidOutcomeIsRejectedAndChangesNothingTest)

bool CampaignInvalidOutcomeIsRejectedAndChangesNothingTest::RunTest(const FString& Parameters)
{
	// Each node kind rejects the outcomes it does not accept; a rejected call fires nothing and keeps the node.
	struct FCase
	{
		ECampaignNodeKind kind;
		std::vector<ECampaignOutcome> bad;
	};
	const FCase cases[] =
	{
		{ ECampaignNodeKind::Text, { ECampaignOutcome::Victory, ECampaignOutcome::Defeat } },
		{ ECampaignNodeKind::Conversation, { ECampaignOutcome::Victory, ECampaignOutcome::Defeat } },
		{ ECampaignNodeKind::Skirmish, { ECampaignOutcome::Completed } },
	};

	for (const FCase& testCase : cases)
	{
		FCampaign campaign;
		FEventLog log;
		log.Attach(campaign);
		campaign.AddNode(MakeNode("n", testCase.kind, "", "n"));
		campaign.AddNode(MakeNode("next", ECampaignNodeKind::Custom));
		campaign.Start();
		const std::string before = log.text;

		for (ECampaignOutcome outcome : testCase.bad)
		{
			TestFalse(TEXT("Invalid outcome rejected"), campaign.CompleteNode(outcome));
			TestEqual(TEXT("Still the same node"), CurrentId(campaign), FName("n"));
			TestEqual(TEXT("Still InNode"), campaign.GetState(), ECampaignState::InNode);
			TestFalse(TEXT("Not completed"), campaign.IsNodeCompleted("n"));
			TestEqual(TEXT("No callback fired"), log.text, before);
		}
	}

	// An out-of-range outcome value is rejected even for Custom
	FCampaign custom;
	custom.AddNode(MakeNode("c", ECampaignNodeKind::Custom));
	custom.Start();
	TestFalse(TEXT("Garbage outcome rejected"), custom.CompleteNode(static_cast<ECampaignOutcome>(42)));
	TestEqual(TEXT("Custom still in node"), custom.GetState(), ECampaignState::InNode);
	return true;
}

CAMPAIGN_TEST(CampaignCustomNodeAcceptsAnyOutcomeTest)

bool CampaignCustomNodeAcceptsAnyOutcomeTest::RunTest(const FString& Parameters)
{
	const ECampaignOutcome outcomes[] = { ECampaignOutcome::Completed, ECampaignOutcome::Victory, ECampaignOutcome::Defeat };
	for (ECampaignOutcome outcome : outcomes)
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("c", ECampaignNodeKind::Custom));
		campaign.AddNode(MakeNode("d", ECampaignNodeKind::Custom));
		campaign.Start();
		TestTrue(TEXT("Custom accepts it"), campaign.CompleteNode(outcome));
		if (outcome == ECampaignOutcome::Defeat)
		{
			TestEqual(TEXT("Defeat without route fails"), campaign.GetState(), ECampaignState::Failed);
		}
		else
		{
			TestEqual(TEXT("Moves on"), CurrentId(campaign), FName("d"));
		}
	}
	return true;
}

CAMPAIGN_TEST(CampaignAddNodeValidationTest)

bool CampaignAddNodeValidationTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	TestFalse(TEXT("Empty id rejected"), campaign.AddNode(MakeNode("")));
	TestTrue(TEXT("First node"), campaign.AddNode(MakeNode("a")));
	TestFalse(TEXT("Duplicate id rejected"), campaign.AddNode(MakeNode("a", ECampaignNodeKind::Skirmish)));
	TestTrue(TEXT("Second node"), campaign.AddNode(MakeNode("b")));
	TestEqual(TEXT("Rejected nodes not stored"), campaign.GetNodeCount(), 2);

	campaign.Start();
	TestFalse(TEXT("AddNode after Start rejected"), campaign.AddNode(MakeNode("c")));
	TestEqual(TEXT("Count unchanged"), campaign.GetNodeCount(), 2);
	return true;
}

CAMPAIGN_TEST(CampaignStartValidationTest)

bool CampaignStartValidationTest::RunTest(const FString& Parameters)
{
	{
		FCampaign empty;
		FEventLog log;
		log.Attach(empty);
		TestFalse(TEXT("Empty campaign cannot start"), empty.Start());
		TestEqual(TEXT("Still NotStarted"), empty.GetState(), ECampaignState::NotStarted);
		TestEqual(TEXT("No callback"), log.text, std::string());
	}

	{
		FCampaign badVictory;
		FEventLog log;
		log.Attach(badVictory);
		badVictory.AddNode(MakeNode("a", ECampaignNodeKind::Text, "ghost"));
		TestFalse(TEXT("Unknown onVictory target"), badVictory.Start());
		TestEqual(TEXT("Still NotStarted"), badVictory.GetState(), ECampaignState::NotStarted);
		TestEqual(TEXT("No callback"), log.text, std::string());
		TestTrue(TEXT("Nodes can still be added after a failed Start"), badVictory.AddNode(MakeNode("ghost")));
		TestTrue(TEXT("Start works once the route is valid"), badVictory.Start());
	}

	{
		FCampaign badDefeat;
		badDefeat.AddNode(MakeNode("a", ECampaignNodeKind::Skirmish, "", "ghost"));
		badDefeat.AddNode(MakeNode("b"));
		TestFalse(TEXT("Unknown onDefeat target"), badDefeat.Start());
		TestEqual(TEXT("Still NotStarted"), badDefeat.GetState(), ECampaignState::NotStarted);
	}

	{
		FCampaign campaign;
		FEventLog log;
		log.Attach(campaign);
		campaign.AddNode(MakeNode("a"));
		campaign.AddNode(MakeNode("b"));
		TestTrue(TEXT("Start"), campaign.Start());
		TestFalse(TEXT("Second Start rejected"), campaign.Start());
		TestEqual(TEXT("Entered once"), log.text, std::string("enter:a"));
		TestEqual(TEXT("Still first node"), CurrentId(campaign), FName("a"));
	}
	return true;
}

CAMPAIGN_TEST(CampaignCompleteBeforeStartAndAfterEndTest)

bool CampaignCompleteBeforeStartAndAfterEndTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("only"));

	TestFalse(TEXT("CompleteNode before Start"), campaign.CompleteNode(ECampaignOutcome::Completed));
	TestFalse(TEXT("GotoNode before Start"), campaign.GotoNode("only"));
	TestEqual(TEXT("Still NotStarted"), campaign.GetState(), ECampaignState::NotStarted);
	TestEqual(TEXT("No callback"), log.text, std::string());

	campaign.Start();
	TestTrue(TEXT("Complete the only node"), campaign.CompleteNode(ECampaignOutcome::Completed));
	const std::string finishedLog = log.text;
	TestFalse(TEXT("CompleteNode after Finished"), campaign.CompleteNode(ECampaignOutcome::Completed));
	TestFalse(TEXT("GotoNode after Finished"), campaign.GotoNode("only"));
	TestEqual(TEXT("Still Finished"), campaign.GetState(), ECampaignState::Finished);
	TestEqual(TEXT("Finished fired once, nothing after"), log.text, finishedLog);
	return true;
}

CAMPAIGN_TEST(CampaignGotoNodeJumpsWithoutCompletingTest)

bool CampaignGotoNodeJumpsWithoutCompletingTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("a"));
	campaign.AddNode(MakeNode("b"));
	campaign.AddNode(MakeNode("c"));
	campaign.Start();

	TestFalse(TEXT("Unknown id rejected"), campaign.GotoNode("ghost"));
	TestFalse(TEXT("Empty id rejected"), campaign.GotoNode(""));
	TestEqual(TEXT("Nothing changed"), log.text, std::string("enter:a"));
	TestEqual(TEXT("Still a"), CurrentId(campaign), FName("a"));

	TestTrue(TEXT("Jump to c"), campaign.GotoNode("c"));
	TestEqual(TEXT("At c"), CurrentId(campaign), FName("c"));
	TestEqual(TEXT("Index of c"), campaign.GetNodeIndex(), 2);
	TestEqual(TEXT("Only an enter event"), log.text, std::string("enter:a enter:c"));
	TestFalse(TEXT("Left node is not completed"), campaign.IsNodeCompleted("a"));
	TestFalse(TEXT("Skipped node is not completed"), campaign.IsNodeCompleted("b"));

	TestTrue(TEXT("Complete c"), campaign.CompleteNode(ECampaignOutcome::Completed));
	TestEqual(TEXT("c was the last in list order"), campaign.GetState(), ECampaignState::Finished);
	return true;
}

CAMPAIGN_TEST(CampaignCallbacksSeeUpdatedStateTest)

bool CampaignCallbacksSeeUpdatedStateTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("a", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("b", ECampaignNodeKind::Skirmish));

	FName currentInCompleted;
	FName currentInEntered;
	FName passedNode;
	ECampaignOutcome passedOutcome = ECampaignOutcome::Completed;
	ECampaignState stateInFailed = ECampaignState::NotStarted;
	FName failedNode;
	bool completedFlagInCompleted = false;
	campaign.OnNodeCompleted = [&](const FCampaignNode& node, ECampaignOutcome outcome)
	{
		passedNode = node.id;
		passedOutcome = outcome;
		completedFlagInCompleted = campaign.IsNodeCompleted(node.id);
		const FCampaignNode* current = campaign.GetCurrentNode();
		currentInCompleted = current ? current->id : FName("<none>");
	};
	campaign.OnNodeEntered = [&](const FCampaignNode& node)
	{
		const FCampaignNode* current = campaign.GetCurrentNode();
		currentInEntered = current ? current->id : FName("<none>");
		TestEqual(TEXT("Entered node is the current one"), node.id, currentInEntered);
	};
	campaign.OnCampaignFailed = [&](const FCampaignNode& node)
	{
		failedNode = node.id;
		stateInFailed = campaign.GetState();
	};
	campaign.Start();

	campaign.CompleteNode(ECampaignOutcome::Victory);
	TestEqual(TEXT("Completed callback gets the finished node"), passedNode, FName("a"));
	TestEqual(TEXT("Completed callback gets the outcome"), passedOutcome, ECampaignOutcome::Victory);
	TestTrue(TEXT("Completed id recorded before the callback"), completedFlagInCompleted);
	TestEqual(TEXT("State already moved to the next node"), currentInCompleted, FName("b"));
	TestEqual(TEXT("Entered callback sees the new node"), currentInEntered, FName("b"));

	campaign.CompleteNode(ECampaignOutcome::Defeat);
	TestEqual(TEXT("Failed callback gets the defeated node"), failedNode, FName("b"));
	TestEqual(TEXT("State already Failed in the callback"), stateInFailed, ECampaignState::Failed);
	TestEqual(TEXT("No current node in Completed on failure"), currentInCompleted, FName("<none>"));
	return true;
}

CAMPAIGN_TEST(CampaignCompleteNodeInsideCallbackIsQueuedTest)

bool CampaignCompleteNodeInsideCallbackIsQueuedTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	campaign.AddNode(MakeNode("a"));
	campaign.AddNode(MakeNode("b"));
	campaign.AddNode(MakeNode("c"));

	// Every node has "nothing to show": completing it from OnNodeEntered must not nest.
	int32 depth = 0;
	int32 maxDepth = 0;
	bool queuedReturn = false;
	campaign.OnNodeEntered = [&](const FCampaignNode& node)
	{
		++depth;
		maxDepth = std::max(maxDepth, depth);
		log.Add("enter:" + node.id);
		const bool accepted = campaign.CompleteNode(ECampaignOutcome::Completed);
		if (node.id == "a")
		{
			queuedReturn = accepted;
			log.Add("after-call:" + node.id); // runs before the queued completion
		}
		--depth;
	};
	campaign.OnNodeCompleted = [&](const FCampaignNode& node, ECampaignOutcome) { log.Add("done:" + node.id); };
	campaign.OnCampaignFinished = [&]() { log.Add("finished"); };

	TestTrue(TEXT("Start"), campaign.Start());
	TestTrue(TEXT("Queued call reports true"), queuedReturn);
	TestEqual(TEXT("Chain ran to the end after Start returned"), campaign.GetState(), ECampaignState::Finished);
	TestEqual(TEXT("Events in order"), log.text,
		std::string("enter:a after-call:a done:a enter:b done:b enter:c done:c finished"));
	TestEqual(TEXT("No recursion"), maxDepth, 1);
	return true;
}

CAMPAIGN_TEST(CampaignQueuedCallIsCheckedAgainWhenRunTest)

bool CampaignQueuedCallIsCheckedAgainWhenRunTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("text", ECampaignNodeKind::Text));
	campaign.AddNode(MakeNode("map", ECampaignNodeKind::Skirmish));
	campaign.AddNode(MakeNode("end", ECampaignNodeKind::Text));

	bool first = false;
	bool second = false;
	bool invalidNow = true;
	bool unknownGoto = true;
	campaign.OnNodeEntered = [&](const FCampaignNode& node)
	{
		if (node.id == "text")
		{
			// both are valid for a Text node now; the second one is not valid anymore once the first has run
			first = campaign.CompleteNode(ECampaignOutcome::Completed);
			second = campaign.CompleteNode(ECampaignOutcome::Completed);
			invalidNow = campaign.CompleteNode(ECampaignOutcome::Victory); // invalid for Text: not queued
			unknownGoto = campaign.GotoNode("ghost");
		}
	};

	campaign.Start();
	TestTrue(TEXT("First queued"), first);
	TestTrue(TEXT("Second queued (valid at call time)"), second);
	TestFalse(TEXT("Invalid outcome not queued"), invalidNow);
	TestFalse(TEXT("Unknown goto not queued"), unknownGoto);
	TestEqual(TEXT("Second one dropped: Completed is invalid for the Skirmish"), CurrentId(campaign), FName("map"));
	TestFalse(TEXT("Skirmish not completed by the dropped call"), campaign.IsNodeCompleted("map"));
	return true;
}

CAMPAIGN_TEST(CampaignGotoNodeInsideCallbackIsQueuedTest)

bool CampaignGotoNodeInsideCallbackIsQueuedTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	campaign.AddNode(MakeNode("a"));
	campaign.AddNode(MakeNode("b"));
	campaign.AddNode(MakeNode("c"));
	bool accepted = false;
	campaign.OnNodeEntered = [&](const FCampaignNode& node)
	{
		log.Add("enter:" + node.id);
		if (node.id == "a")
		{
			accepted = campaign.GotoNode("c");
			log.Add("after-call");
		}
	};
	campaign.Start();
	TestTrue(TEXT("Queued goto reports true"), accepted);
	TestEqual(TEXT("Jump ran after the callback"), log.text, std::string("enter:a after-call enter:c"));
	TestEqual(TEXT("At c"), CurrentId(campaign), FName("c"));
	return true;
}

CAMPAIGN_TEST(CampaignStructuralCallsInsideCallbackAreRejectedTest)

bool CampaignStructuralCallsInsideCallbackAreRejectedTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("a"));
	campaign.AddNode(MakeNode("b"));
	const FCampaign::FSnapshot snapshot = campaign.Save();

	bool addNode = true;
	bool start = true;
	bool restore = true;
	campaign.OnNodeEntered = [&](const FCampaignNode&)
	{
		addNode = campaign.AddNode(MakeNode("late"));
		start = campaign.Start();
		restore = campaign.Restore(snapshot);
	};
	campaign.Start();

	TestFalse(TEXT("AddNode inside a callback"), addNode);
	TestFalse(TEXT("Start inside a callback"), start);
	TestFalse(TEXT("Restore inside a callback"), restore);
	TestEqual(TEXT("Node list unchanged"), campaign.GetNodeCount(), 2);
	TestEqual(TEXT("Still in the first node"), CurrentId(campaign), FName("a"));
	return true;
}

CAMPAIGN_TEST(CampaignResetInsideCallbackStopsTheOperationTest)

bool CampaignResetInsideCallbackStopsTheOperationTest::RunTest(const FString& Parameters)
{
	// Reset inside OnNodeCompleted: the next node is never entered and the queued call is cleared.
	{
		FCampaign campaign;
		FEventLog log;
		log.Attach(campaign);
		campaign.AddNode(MakeNode("a"));
		campaign.AddNode(MakeNode("b"));
		campaign.SetAttribute("gold", 5);
		bool startInCallback = true;
		campaign.OnNodeCompleted = [&](const FCampaignNode& node, ECampaignOutcome)
		{
			log.Add("done:" + node.id);
			campaign.CompleteNode(ECampaignOutcome::Completed); // queued, then cleared by the Reset
			campaign.Reset();
			startInCallback = campaign.Start(); // NotStarted now, but still inside a callback
		};
		campaign.Start();
		campaign.CompleteNode(ECampaignOutcome::Completed);

		TestFalse(TEXT("Start inside a callback is rejected"), startInCallback);
		TestEqual(TEXT("Next node not entered after Reset"), log.text, std::string("enter:a done:a"));
		TestEqual(TEXT("NotStarted"), campaign.GetState(), ECampaignState::NotStarted);
		TestNull(TEXT("No node"), campaign.GetCurrentNode());
		TestFalse(TEXT("Completed ids cleared"), campaign.IsNodeCompleted("a"));
		TestEqual(TEXT("Attributes cleared"), campaign.GetAttribute("gold", -1), -1);
		TestEqual(TEXT("Nodes kept"), campaign.GetNodeCount(), 2);

		// and the campaign is usable again
		campaign.OnNodeCompleted = nullptr;
		TestTrue(TEXT("Start again"), campaign.Start());
		TestEqual(TEXT("Back at the first node"), CurrentId(campaign), FName("a"));
	}

	// Reset inside OnCampaignFinished leaves a clean NotStarted campaign (a new run needs no AddNode).
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("a"));
		campaign.OnCampaignFinished = [&]() { campaign.Reset(); };
		campaign.Start();
		campaign.CompleteNode(ECampaignOutcome::Completed);
		TestEqual(TEXT("NotStarted after Reset in OnCampaignFinished"), campaign.GetState(), ECampaignState::NotStarted);
		TestTrue(TEXT("Second run"), campaign.Start());
	}

	// Reset inside OnNodeEntered drops what was queued before it.
	{
		FCampaign campaign;
		FEventLog log;
		campaign.AddNode(MakeNode("a"));
		campaign.AddNode(MakeNode("b"));
		campaign.OnNodeEntered = [&](const FCampaignNode& node)
		{
			log.Add("enter:" + node.id);
			campaign.CompleteNode(ECampaignOutcome::Completed);
			campaign.Reset();
		};
		campaign.Start();
		TestEqual(TEXT("Only the first node entered"), log.text, std::string("enter:a"));
		TestEqual(TEXT("NotStarted"), campaign.GetState(), ECampaignState::NotStarted);
	}
	return true;
}

CAMPAIGN_TEST(CampaignAttributeBagTest)

bool CampaignAttributeBagTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	TestEqual(TEXT("Default fallback"), campaign.GetAttribute("gold"), 0);
	TestEqual(TEXT("Custom fallback"), campaign.GetAttribute("gold", 7), 7);

	campaign.SetAttribute("gold", 100);
	campaign.SetAttribute("route", -2);
	TestEqual(TEXT("Stored value"), campaign.GetAttribute("gold", 7), 100);
	TestEqual(TEXT("Negative value"), campaign.GetAttribute("route"), -2);

	campaign.SetAttribute("gold", 0);
	TestEqual(TEXT("A stored zero beats the fallback"), campaign.GetAttribute("gold", 7), 0);

	// attributes survive the whole run, not only before Start
	campaign.AddNode(MakeNode("a"));
	campaign.Start();
	campaign.SetAttribute("survivors", 3);
	campaign.CompleteNode(ECampaignOutcome::Completed);
	TestEqual(TEXT("Kept across nodes and after Finished"), campaign.GetAttribute("survivors"), 3);
	return true;
}

CAMPAIGN_TEST(CampaignSaveRestoreRoundTripTest)

bool CampaignSaveRestoreRoundTripTest::RunTest(const FString& Parameters)
{
	FCampaign original;
	AddNineNodeFlow(original);
	original.Start();
	original.SetAttribute("gold", 120);
	original.SetAttribute("route", 2);
	for (int32 i = 0; i < 3; ++i)
	{
		original.CompleteNode(ValidOutcomeFor(original.GetCurrentNode()));
	}
	TestEqual(TEXT("Playing map_02"), CurrentId(original), FName("map_02"));

	const FCampaign::FSnapshot snapshot = original.Save();
	TestEqual(TEXT("Snapshot state"), snapshot.state, ECampaignState::InNode);
	TestEqual(TEXT("Snapshot node"), snapshot.currentNode, FName("map_02"));
	TestEqual(TEXT("Snapshot completed count"), static_cast<int32>(snapshot.completed.size()), 3);
	if (snapshot.completed.size() == 3)
	{
		TestEqual(TEXT("Completion order kept (1)"), snapshot.completed[0], FName("intro"));
		TestEqual(TEXT("Completion order kept (2)"), snapshot.completed[1], FName("map_01"));
		TestEqual(TEXT("Completion order kept (3)"), snapshot.completed[2], FName("talk_01"));
	}
	TestEqual(TEXT("Snapshot attribute"), snapshot.attributes.at("gold"), 120);

	// a fresh campaign built from the same data, like after restarting the game
	FCampaign loaded;
	FEventLog log;
	log.Attach(loaded);
	AddNineNodeFlow(loaded);
	TestTrue(TEXT("Restore"), loaded.Restore(snapshot));

	TestEqual(TEXT("Restored state"), loaded.GetState(), ECampaignState::InNode);
	TestEqual(TEXT("Restored node"), CurrentId(loaded), FName("map_02"));
	TestEqual(TEXT("Restored index"), loaded.GetNodeIndex(), 3);
	TestEqual(TEXT("OnNodeEntered fired for the saved node"), log.text, std::string("enter:map_02"));
	TestTrue(TEXT("Completed restored"), loaded.IsNodeCompleted("map_01"));
	TestFalse(TEXT("Current is not completed"), loaded.IsNodeCompleted("map_02"));
	TestEqual(TEXT("Attribute restored"), loaded.GetAttribute("gold"), 120);
	TestEqual(TEXT("Second attribute restored"), loaded.GetAttribute("route"), 2);

	// saving the restored campaign gives the same data back
	const FCampaign::FSnapshot second = loaded.Save();
	TestEqual(TEXT("Same node"), second.currentNode, snapshot.currentNode);
	TestTrue(TEXT("Same completed"), second.completed == snapshot.completed);
	TestTrue(TEXT("Same attributes"), second.attributes == snapshot.attributes);

	// it carries on from there
	TestTrue(TEXT("Continue"), loaded.CompleteNode(ECampaignOutcome::Victory));
	TestEqual(TEXT("Next node after the saved one"), CurrentId(loaded), FName("map_03"));
	return true;
}

CAMPAIGN_TEST(CampaignSaveRestoreNotStartedFinishedAndFailedTest)

bool CampaignSaveRestoreNotStartedFinishedAndFailedTest::RunTest(const FString& Parameters)
{
	// NotStarted
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("a"));
		campaign.SetAttribute("k", 1);
		const FCampaign::FSnapshot snapshot = campaign.Save();
		TestEqual(TEXT("Saved NotStarted"), snapshot.state, ECampaignState::NotStarted);
		TestTrue(TEXT("No current node saved"), snapshot.currentNode.empty());

		FCampaign other;
		other.AddNode(MakeNode("a"));
		TestTrue(TEXT("Restore NotStarted"), other.Restore(snapshot));
		TestEqual(TEXT("NotStarted"), other.GetState(), ECampaignState::NotStarted);
		TestEqual(TEXT("Attribute restored"), other.GetAttribute("k"), 1);
		TestTrue(TEXT("Can start afterwards"), other.Start());
	}

	// Finished: restored without any callback
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("a"));
		campaign.Start();
		campaign.CompleteNode(ECampaignOutcome::Completed);
		const FCampaign::FSnapshot snapshot = campaign.Save();
		TestEqual(TEXT("Saved Finished"), snapshot.state, ECampaignState::Finished);
		TestTrue(TEXT("No current node in a finished snapshot"), snapshot.currentNode.empty());

		FCampaign other;
		FEventLog log;
		log.Attach(other);
		other.AddNode(MakeNode("a"));
		TestTrue(TEXT("Restore Finished"), other.Restore(snapshot));
		TestEqual(TEXT("Finished"), other.GetState(), ECampaignState::Finished);
		TestTrue(TEXT("Completed restored"), other.IsNodeCompleted("a"));
		TestEqual(TEXT("No callback fired"), log.text, std::string());
		TestFalse(TEXT("Nothing to complete"), other.CompleteNode(ECampaignOutcome::Completed));
	}

	// Failed
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("m", ECampaignNodeKind::Skirmish));
		campaign.Start();
		campaign.CompleteNode(ECampaignOutcome::Defeat);
		const FCampaign::FSnapshot snapshot = campaign.Save();
		TestEqual(TEXT("Saved Failed"), snapshot.state, ECampaignState::Failed);

		FCampaign other;
		other.AddNode(MakeNode("m", ECampaignNodeKind::Skirmish));
		TestTrue(TEXT("Restore Failed"), other.Restore(snapshot));
		TestEqual(TEXT("Failed"), other.GetState(), ECampaignState::Failed);
	}

	// Restore over a running campaign replaces its state
	{
		FCampaign campaign;
		campaign.AddNode(MakeNode("a"));
		campaign.AddNode(MakeNode("b"));
		campaign.Start();
		campaign.SetAttribute("old", 9);
		campaign.CompleteNode(ECampaignOutcome::Completed);
		FCampaign::FSnapshot snapshot;
		snapshot.state = ECampaignState::InNode;
		snapshot.currentNode = "a";
		TestTrue(TEXT("Restore back to a"), campaign.Restore(snapshot));
		TestEqual(TEXT("At a"), CurrentId(campaign), FName("a"));
		TestFalse(TEXT("Completed replaced"), campaign.IsNodeCompleted("a"));
		TestEqual(TEXT("Attributes replaced"), campaign.GetAttribute("old", -1), -1);
	}
	return true;
}

CAMPAIGN_TEST(CampaignRestoreRejectsInvalidDataAndChangesNothingTest)

bool CampaignRestoreRejectsInvalidDataAndChangesNothingTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	AddNineNodeFlow(campaign);
	campaign.Start();
	campaign.CompleteNode(ECampaignOutcome::Completed); // now at map_01
	campaign.SetAttribute("gold", 10);
	const std::string logBefore = log.text;

	FCampaign::FSnapshot unknownCurrent;
	unknownCurrent.state = ECampaignState::InNode;
	unknownCurrent.currentNode = "ghost";

	FCampaign::FSnapshot emptyCurrent;
	emptyCurrent.state = ECampaignState::InNode;

	FCampaign::FSnapshot unknownCompleted;
	unknownCompleted.state = ECampaignState::InNode;
	unknownCompleted.currentNode = "talk_01";
	unknownCompleted.completed = { "intro", "ghost" };

	FCampaign::FSnapshot finishedWithNode;
	finishedWithNode.state = ECampaignState::Finished;
	finishedWithNode.currentNode = "intro";

	FCampaign::FSnapshot garbageState;
	garbageState.state = static_cast<ECampaignState>(99);

	const FCampaign::FSnapshot* bad[] = { &unknownCurrent, &emptyCurrent, &unknownCompleted, &finishedWithNode, &garbageState };
	for (const FCampaign::FSnapshot* snapshot : bad)
	{
		TestFalse(TEXT("Invalid snapshot rejected"), campaign.Restore(*snapshot));
		TestEqual(TEXT("State untouched"), campaign.GetState(), ECampaignState::InNode);
		TestEqual(TEXT("Node untouched"), CurrentId(campaign), FName("map_01"));
		TestTrue(TEXT("Completed untouched"), campaign.IsNodeCompleted("intro"));
		TestEqual(TEXT("Attribute untouched"), campaign.GetAttribute("gold"), 10);
		TestEqual(TEXT("No callback fired"), log.text, logBefore);
	}

	// a campaign whose routes are invalid cannot be restored either
	FCampaign broken;
	broken.AddNode(MakeNode("a", ECampaignNodeKind::Text, "ghost"));
	FCampaign::FSnapshot fine;
	fine.state = ECampaignState::InNode;
	fine.currentNode = "a";
	TestFalse(TEXT("Invalid routes rejected"), broken.Restore(fine));
	TestEqual(TEXT("Still NotStarted"), broken.GetState(), ECampaignState::NotStarted);

	// a campaign with no nodes has nothing to restore into
	FCampaign empty;
	TestFalse(TEXT("Unknown id in an empty campaign"), empty.Restore(fine));
	return true;
}

CAMPAIGN_TEST(CampaignRevisitedNodeIsRecordedOnceTest)

bool CampaignRevisitedNodeIsRecordedOnceTest::RunTest(const FString& Parameters)
{
	// map loops back to itself on defeat ("try again"); the second pass wins.
	FCampaign campaign;
	campaign.AddNode(MakeNode("map", ECampaignNodeKind::Skirmish, "", "map"));
	campaign.AddNode(MakeNode("end", ECampaignNodeKind::Text));
	campaign.Start();

	TestTrue(TEXT("Defeat loops"), campaign.CompleteNode(ECampaignOutcome::Defeat));
	TestEqual(TEXT("Back on the map"), CurrentId(campaign), FName("map"));
	TestTrue(TEXT("Victory"), campaign.CompleteNode(ECampaignOutcome::Victory));
	TestEqual(TEXT("Moved on"), CurrentId(campaign), FName("end"));
	TestEqual(TEXT("Recorded once"), static_cast<int32>(campaign.Save().completed.size()), 1);
	return true;
}

CAMPAIGN_TEST(CampaignResetAfterFinishedAllowsSecondRunTest)

bool CampaignResetAfterFinishedAllowsSecondRunTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FEventLog log;
	log.Attach(campaign);
	campaign.AddNode(MakeNode("a"));
	campaign.AddNode(MakeNode("b", ECampaignNodeKind::Skirmish));
	campaign.Start();
	campaign.SetAttribute("gold", 50);
	campaign.CompleteNode(ECampaignOutcome::Completed);
	campaign.CompleteNode(ECampaignOutcome::Victory);
	TestEqual(TEXT("Finished"), campaign.GetState(), ECampaignState::Finished);

	campaign.Reset();
	TestEqual(TEXT("NotStarted"), campaign.GetState(), ECampaignState::NotStarted);
	TestNull(TEXT("No node"), campaign.GetCurrentNode());
	TestEqual(TEXT("No index"), campaign.GetNodeIndex(), -1);
	TestFalse(TEXT("Completed cleared"), campaign.IsNodeCompleted("a"));
	TestEqual(TEXT("Attributes cleared"), campaign.GetAttribute("gold", -1), -1);
	TestEqual(TEXT("Nodes kept"), campaign.GetNodeCount(), 2);
	TestTrue(TEXT("Nodes can be added again"), campaign.AddNode(MakeNode("c")));

	log.text.clear();
	TestTrue(TEXT("Second Start"), campaign.Start());
	TestEqual(TEXT("Back at the first node"), CurrentId(campaign), FName("a"));
	TestEqual(TEXT("Entered again"), log.text, std::string("enter:a"));
	TestTrue(TEXT("Second run works"), campaign.CompleteNode(ECampaignOutcome::Completed));

	// Reset after Failed too
	FCampaign failed;
	failed.AddNode(MakeNode("m", ECampaignNodeKind::Skirmish));
	failed.Start();
	failed.CompleteNode(ECampaignOutcome::Defeat);
	failed.Reset();
	TestEqual(TEXT("NotStarted after Failed"), failed.GetState(), ECampaignState::NotStarted);
	TestTrue(TEXT("Restart after Failed"), failed.Start());
	return true;
}

CAMPAIGN_TEST(CampaignNodeParamsAreCopiedAndNotInterpretedTest)

bool CampaignNodeParamsAreCopiedAndNotInterpretedTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	FCampaignNode node = MakeNode("custom", ECampaignNodeKind::Custom);
	node.params["difficulty"] = 3;
	node.params["weird"] = -7;
	campaign.AddNode(node);
	node.params["difficulty"] = 99; // changing the source later must not affect the campaign
	node.id = "other";

	int32 seenDifficulty = 0;
	FName seenKey;
	campaign.OnNodeEntered = [&](const FCampaignNode& entered)
	{
		seenDifficulty = entered.params.at("difficulty");
		seenKey = entered.id;
	};
	campaign.Start();
	TestEqual(TEXT("Params copied"), seenDifficulty, 3);
	TestEqual(TEXT("Id copied"), seenKey, FName("custom"));
	TestEqual(TEXT("Second param"), campaign.GetCurrentNode()->params.at("weird"), -7);
	return true;
}

CAMPAIGN_TEST(CampaignSkirmishVictoryFromBattleControllerAdvancesTest)

bool CampaignSkirmishVictoryFromBattleControllerAdvancesTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("map_01", ECampaignNodeKind::Skirmish, "", "game_over"));
	campaign.AddNode(MakeNode("talk_01", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("game_over", ECampaignNodeKind::Text));
	campaign.Start();

	// the client builds a battle for the skirmish node and forwards OnWinnerDeclared
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	const FBattleQueries* query = controller.GetQueryController();
	int32 winnerEvents = 0;
	controller.OnWinnerDeclared = [&](ETeams winner)
	{
		++winnerEvents;
		campaign.CompleteNode(winner == ETeams::Player ? ECampaignOutcome::Victory : ECampaignOutcome::Defeat);
	};

	TestTrue(TEXT("Battle started"), controller.StartBattle(MakeDuel()));
	TestEqual(TEXT("Campaign waits on the skirmish"), CurrentId(campaign), FName("map_01"));

	FBaseUnit* player = query->GetUnitAt({ 1, 1 });
	FBaseUnit* enemy = query->GetUnitAt({ 2, 1 });
	while (!query->HasWinner())
	{
		controller.AttackUnitWithWeapon(player, enemy);
		if (!query->HasWinner())
		{
			controller.EndTurn();
			controller.AttackUnitWithWeapon(enemy, player);
			if (!query->HasWinner())
			{
				controller.EndTurn();
			}
		}
	}

	TestEqual(TEXT("One winner event"), winnerEvents, 1);
	TestEqual(TEXT("Player won"), query->GetWinner(), ETeams::Player);
	TestTrue(TEXT("Skirmish node completed by the battle result"), campaign.IsNodeCompleted("map_01"));
	TestEqual(TEXT("Campaign moved to the next node"), CurrentId(campaign), FName("talk_01"));
	return true;
}

CAMPAIGN_TEST(CampaignSkirmishDefeatFromBattleControllerRoutesToOnDefeatTest)

bool CampaignSkirmishDefeatFromBattleControllerRoutesToOnDefeatTest::RunTest(const FString& Parameters)
{
	FCampaign campaign;
	campaign.AddNode(MakeNode("map_01", ECampaignNodeKind::Skirmish, "", "game_over"));
	campaign.AddNode(MakeNode("talk_01", ECampaignNodeKind::Conversation));
	campaign.AddNode(MakeNode("game_over", ECampaignNodeKind::Text));
	campaign.Start();

	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	const FBattleQueries* query = controller.GetQueryController();
	controller.OnWinnerDeclared = [&](ETeams winner)
	{
		campaign.CompleteNode(winner == ETeams::Player ? ECampaignOutcome::Victory : ECampaignOutcome::Defeat);
	};
	controller.StartBattle(MakeDuel());

	FBaseUnit* player = query->GetUnitAt({ 1, 1 });
	FBaseUnit* enemy = query->GetUnitAt({ 2, 1 });
	while (!query->HasWinner())
	{
		// the player does nothing; the enemy wins
		controller.EndTurn();
		controller.AttackUnitWithWeapon(enemy, player);
		if (!query->HasWinner())
		{
			controller.EndTurn();
		}
	}

	TestEqual(TEXT("Enemy won"), query->GetWinner(), ETeams::Enemy);
	TestEqual(TEXT("Defeat routed to onDefeat"), CurrentId(campaign), FName("game_over"));
	TestTrue(TEXT("Defeated skirmish is recorded"), campaign.IsNodeCompleted("map_01"));
	return true;
}
