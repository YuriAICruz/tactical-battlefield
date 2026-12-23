// Choices: expected tests 41-50.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
// A question with the given choices, each leading to the node of the same name.
FDialogDefinition Question(const std::vector<std::string>& choices, const std::vector<std::string>& locked = {})
{
	FDialogNode ask = Line("ask");
	std::vector<FDialogNode> nodes{ask};
	for (const std::string& id : choices)
	{
		FDialogChoice choice = Choice(id, id);
		for (const std::string& name : locked)
		{
			if (name == id)
			{
				choice.conditions = {{"global", "key", EDialogCompare::Equal, FDialogValue::Number(1)}};
			}
		}
		nodes.front().choices.push_back(choice);
		FDialogNode target = Line(id);
		target.end = true;
		nodes.push_back(target);
	}
	return Dialog("q", nodes);
}

std::string Selected(const FDialogManager& manager, FDialogSessionId session)
{
	for (const FDialogChoiceView& choice : manager.GetView(session).choices)
	{
		if (choice.selected)
		{
			return choice.id;
		}
	}
	return {};
}

void Tap(FDialogManager& manager, FDialogSessionId session, EDialogCommand command)
{
	manager.Press(session, command);
	manager.Release(session, command);
}
}

DIALOG_TEST(TwoChoicesTest, "Choice.T041_T042_ShowsChoices")
{
	for (const std::vector<std::string>& ids : {std::vector<std::string>{"a", "b"},
	                                            std::vector<std::string>{"a", "b", "c", "d"}})
	{
		FDialogManager manager;
		const FDialogSessionId session = Run(manager, Question(ids));
		const FDialogView view = manager.GetView(session);
		TestEqual(TEXT("count"), view.choices.size(), ids.size());
		TestEqual(TEXT("last"), view.choices.back().id, ids.back());
		TestEqual(TEXT("text"), view.choices.back().lines.front(), "text_" + ids.back());
	}
	return true;
}

DIALOG_TEST(CursorTest, "Choice.T043_T044_T045_NavigateAndConfirm")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Question({"a", "b", "c"}));
	TestEqual(TEXT("first"), Selected(manager, session), std::string("a"));
	Tap(manager, session, EDialogCommand::Down);
	TestEqual(TEXT("down"), Selected(manager, session), std::string("b"));
	Tap(manager, session, EDialogCommand::Up);
	Tap(manager, session, EDialogCommand::Up);
	TestEqual(TEXT("wraps"), Selected(manager, session), std::string("c"));
	Tap(manager, session, EDialogCommand::Confirm);
	TestEqual(TEXT("branch"), NodeId(manager, session), std::string("c"));
	return true;
}

DIALOG_TEST(ChoiceLinesTest, "Choice.T046_T047_LongAndMultilineChoices")
{
	FTexts texts;
	texts.entries = {{"text_ask", "Well?"}, {"text_a", "No"}, {"text_b", "I will take the village road"}};
	FDialogManager manager;
	manager.SetTextSource(&texts);
	manager.SetPageSize(12, 0);
	const FDialogSessionId session = Run(manager, Question({"a", "b"}));
	const FDialogView view = manager.GetView(session);
	TestEqual(TEXT("short"), view.choices[0].lines.size(), size_t{1});
	TestEqual(TEXT("long"), view.choices[1].lines.size(), size_t{3});
	TestEqual(TEXT("last line"), view.choices[1].lines[2], std::string("road"));
	return true;
}

DIALOG_TEST(DefaultChoiceTest, "Choice.T048_DefaultChoice")
{
	FDialogDefinition definition = Question({"a", "b"});
	definition.nodes[0].defaultChoice = 1;
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, definition);
	TestEqual(TEXT("default"), Selected(manager, session), std::string("b"));
	return true;
}

DIALOG_TEST(DisabledChoiceTest, "Choice.T049_DisabledChoice")
{
	FDialogDefinition definition = Question({"a", "b", "c"}, {"a", "b"});
	definition.nodes[0].choices[1].hideWhenDisabled = true;
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, definition);
	const FDialogView view = manager.GetView(session);
	TestEqual(TEXT("hidden one left out"), view.choices.size(), size_t{2});
	TestFalse(TEXT("shown as disabled"), view.choices[0].enabled);
	TestEqual(TEXT("cursor on the enabled one"), Selected(manager, session), std::string("c"));
	Tap(manager, session, EDialogCommand::Down);
	TestEqual(TEXT("cursor stays"), Selected(manager, session), std::string("c"));
	TestFalse(TEXT("cannot choose"), manager.Choose(session, 0));
	TestFalse(TEXT("nor the hidden one"), manager.Choose(session, 1));
	TestTrue(TEXT("enabled"), manager.Choose(session, view.choices[1].index));
	return true;
}

DIALOG_TEST(NoValidChoiceTest, "Choice.T050_NoValidChoice")
{
	FDialogDefinition definition = Question({"a"}, {"a"});
	{
		FDialogManager manager;
		const FDialogSessionId session = Run(manager, definition);
		TestEqual(TEXT("ends"), manager.GetState(session), EDialogState::Cancelled);
		TestFalse(TEXT("nothing to choose"), manager.Choose(session, 0));
	}
	definition.nodes[0].fallback = "a";
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, definition);
	TestEqual(TEXT("fallback"), NodeId(manager, session), std::string("a"));
	return true;
}

DIALOG_TEST(ChoicesAfterTextTest, "Choice.T044_ChoicesWaitForTheText")
{
	FDialogManager manager;
	manager.SetTextSpeed(1.0f);
	const FDialogSessionId session = Run(manager, Question({"a", "b"}));
	TestTrue(TEXT("no choices yet"), manager.GetView(session).choices.empty());
	TestFalse(TEXT("cannot choose"), manager.Choose(session, 0));
	Tap(manager, session, EDialogCommand::Confirm);
	TestEqual(TEXT("still on the question"), NodeId(manager, session), std::string("ask"));
	TestEqual(TEXT("shown"), manager.GetView(session).choices.size(), size_t{2});
	return true;
}
