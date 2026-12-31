// Branching and conditions: expected tests 53-59 and 107.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
// "ask" goes to "yes" when every condition passes, else to "no".
FDialogDefinition Gate(std::vector<FDialogCondition> conditions)
{
	FDialogNode ask = Line("ask");
	ask.branches = {{std::move(conditions), "yes"}};
	ask.next = "no";
	FDialogNode yes = Line("yes");
	yes.end = true;
	return Dialog("gate", {ask, yes, Line("no")});
}

std::string After(FDialogManager& manager, const FDialogDefinition& definition)
{
	const FDialogSessionId session = Run(manager, definition);
	manager.Next(session);
	return NodeId(manager, session);
}

std::string Passing(const FGameState& state, const FDialogCondition& condition)
{
	FDialogManager manager;
	manager.SetState(&state);
	return After(manager, Gate({condition}));
}
}

DIALOG_TEST(GameStateTest, "Condition.T053_T054_T055_T056_GameState")
{
	FGameState state;
	state.values = {{"world/night", FDialogValue::Number(1)},
	                {"item/potion", FDialogValue::Number(3)},
	                {"quest/ford", FDialogValue::Text("done")},
	                {"relation/mara", FDialogValue::Number(20)}};
	TestEqual(TEXT("game state"), Passing(state, When("world", "night", EDialogCompare::Equal, 1)), std::string("yes"));
	TestEqual(TEXT("inventory"), Passing(state, When("item", "potion", EDialogCompare::GreaterEqual, 4)),
	          std::string("no"));
	TestEqual(TEXT("quest"),
	          Passing(state, {"quest", "ford", EDialogCompare::Equal, FDialogValue::Text("done")}), std::string("yes"));
	TestEqual(TEXT("relationship"), Passing(state, When("relation", "mara", EDialogCompare::Greater, 10)),
	          std::string("yes"));
	TestEqual(TEXT("unknown value fails"), Passing(state, When("item", "sword", EDialogCompare::Equal, 0)),
	          std::string("no"));
	return true;
}

DIALOG_TEST(CompareTest, "Condition.T053_Comparisons")
{
	FGameState state;
	state.values = {{"n/x", FDialogValue::Number(5)}, {"n/name", FDialogValue::Text("b")}};
	const std::pair<EDialogCompare, const char*> cases[] = {
		{EDialogCompare::Equal, "no"},   {EDialogCompare::NotEqual, "yes"}, {EDialogCompare::Less, "no"},
		{EDialogCompare::LessEqual, "no"}, {EDialogCompare::Greater, "yes"},  {EDialogCompare::GreaterEqual, "yes"}};
	for (const auto& [compare, expected] : cases)
	{
		TestEqual(TEXT("5 against 4"), Passing(state, When("n", "x", compare, 4)), std::string(expected));
	}
	TestEqual(TEXT("text has no order"), Passing(state, When("n", "name", EDialogCompare::Greater, 0)),
	          std::string("no"));
	return true;
}

DIALOG_TEST(PreviousChoiceTest, "Condition.T057_PreviousChoice")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("brave", ""), Choice("shy", "")};
	const FDialogCondition wasBrave{"choice", "meet/ask", EDialogCompare::Equal, FDialogValue::Text("brave")};
	for (const bool brave : {true, false})
	{
		FDialogManager manager;
		const FDialogSessionId first = Run(manager, Dialog("meet", {ask}));
		manager.Choose(first, brave ? 0 : 1);
		TestEqual(TEXT("remembered"), After(manager, Gate({wasBrave})), std::string(brave ? "yes" : "no"));
	}
	FDialogManager manager;
	TestEqual(TEXT("never chosen"), After(manager, Gate({wasBrave})), std::string("no"));
	return true;
}

DIALOG_TEST(AllConditionsTest, "Condition.T058_T059_AllMustPassElseFallback")
{
	const std::vector<FDialogCondition> both{When("global", "a", EDialogCompare::Equal, 1),
	                                         When("global", "b", EDialogCompare::Equal, 1)};
	for (int32 set = 0; set <= 2; ++set)
	{
		FDialogManager manager;
		manager.SetGlobal("a", FDialogValue::Number(set >= 1 ? 1 : 0));
		manager.SetGlobal("b", FDialogValue::Number(set >= 2 ? 1 : 0));
		TestEqual(TEXT("both needed"), After(manager, Gate(both)), std::string(set == 2 ? "yes" : "no"));
	}

	// First matching branch wins; a branch without target ends the dialogue.
	FDialogNode ask = Line("ask");
	ask.branches = {{{When("global", "a", EDialogCompare::Equal, 1)}, ""}, {{}, "other"}};
	FDialogManager manager;
	manager.SetGlobal("a", FDialogValue::Number(1));
	const FDialogSessionId session = Run(manager, Dialog("d", {ask, Line("other")}));
	manager.Next(session);
	TestEqual(TEXT("ended"), manager.GetState(session), EDialogState::Finished);
	return true;
}

DIALOG_TEST(TimeTest, "Condition.T107_TimeAndWorld")
{
	FGameState state;
	state.values = {{"time/hour", FDialogValue::Number(23)}};
	TestEqual(TEXT("night"), Passing(state, When("time", "hour", EDialogCompare::GreaterEqual, 20)),
	          std::string("yes"));
	state.values["time/hour"] = FDialogValue::Number(9);
	TestEqual(TEXT("day"), Passing(state, When("time", "hour", EDialogCompare::GreaterEqual, 20)), std::string("no"));
	return true;
}
