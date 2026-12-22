// Variables and dynamic text: expected tests 61-70.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
std::string Shown(const std::string& text, FDialogManager& manager, FTexts& texts)
{
	texts.entries["text_one"] = text;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	const FDialogView view = manager.GetView(session);
	return view.lines.empty() ? std::string() : view.lines.front();
}

FDialogAction Act(const std::string& type, const std::string& key, int64 value)
{
	return {type, key, FDialogValue::Number(value)};
}
}

DIALOG_TEST(PlaceholderTest, "Variable.T061_T066_Placeholders")
{
	FGameState state;
	state.values = {{"text/player", FDialogValue::Text("Sam")},  {"npc/smith", FDialogValue::Text("Borin")},
	                {"item/potion", FDialogValue::Text("Potion")}, {"quest/ford", FDialogValue::Text("The Ford")},
	                {"count/gold", FDialogValue::Number(120)}};
	FTexts texts;
	FDialogManager manager;
	manager.SetTextSource(&texts);
	manager.SetState(&state);
	TestEqual(TEXT("player name"), Shown("Hello, {player}!", manager, texts), std::string("Hello, Sam!"));
	TestEqual(TEXT("npc name"), Shown("Ask {npc:smith}.", manager, texts), std::string("Ask Borin."));
	TestEqual(TEXT("number"), Shown("{count:gold} gold", manager, texts), std::string("120 gold"));
	TestEqual(TEXT("item"), Shown("A {item:potion}", manager, texts), std::string("A Potion"));
	TestEqual(TEXT("quest"), Shown("{quest:ford} begins", manager, texts), std::string("The Ford begins"));
	TestEqual(TEXT("unknown stays"), Shown("{nobody} and {x:y}", manager, texts), std::string("{nobody} and {x:y}"));
	TestEqual(TEXT("braces"), Shown("{{player} {", manager, texts), std::string("{player} {"));
	TestEqual(TEXT("stray brace"), Shown("{gold {player}", manager, texts), std::string("{gold Sam"));
	TestEqual(TEXT("open at the end"), Shown("a {player", manager, texts), std::string("a {player"));
	return true;
}

DIALOG_TEST(ScopeTest, "Variable.T067_T068_LocalAndGlobal")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId first = manager.Create("a");
	const FDialogSessionId second = manager.Create("a");
	TestTrue(TEXT("local"), manager.SetLocal(first, "x", FDialogValue::Number(1)));
	TestTrue(TEXT("global"), manager.SetGlobal("y", FDialogValue::Text("all")));
	TestEqual(TEXT("own session"), manager.GetLocal(first, "x").number, int64{1});
	TestEqual(TEXT("not the other"), manager.GetLocal(second, "x").number, int64{0});
	TestEqual(TEXT("shared"), manager.GetGlobal("y").text, std::string("all"));
	TestFalse(TEXT("needs a session"), manager.SetLocal(99, "x", FDialogValue()));
	TestFalse(TEXT("needs a name"), manager.SetGlobal("", FDialogValue()));
	return true;
}

DIALOG_TEST(ModifyTest, "Variable.T069_T070_ChangedBeforeTheNextCondition")
{
	FDialogNode first = Line("one");
	first.actions = {Act("set_local", "visits", 1), Act("add_local", "visits", 2), Act("add_global", "total", 5)};
	first.branches = {{{When("local", "visits", EDialogCompare::Equal, 3)}, "right"}};
	FDialogNode middle = Line("wrong");
	middle.end = true;
	FDialogNode hidden = Line("right");
	hidden.actionOnly = true;
	hidden.textId.clear();
	hidden.actions = {Act("set_local", "seen", 1)};
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("pay", ""), Choice("free", "")};
	ask.choices[0].actions = {Act("add_global", "total", -2)};
	ask.choices[1].conditions = {When("local", "seen", EDialogCompare::Equal, 1)};

	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {first, middle, hidden, ask}));
	TestEqual(TEXT("global changed"), manager.GetGlobal("total").number, int64{5});
	manager.Next(session);
	TestEqual(TEXT("through the action-only node"), NodeId(manager, session), std::string("ask"));
	TestTrue(TEXT("condition sees it"), manager.GetView(session).choices[1].enabled);
	manager.Choose(session, 0);
	TestEqual(TEXT("choice action"), manager.GetGlobal("total").number, int64{3});
	return true;
}

DIALOG_TEST(SaturateTest, "Variable.T069_CountersDoNotWrap")
{
	FDialogNode node = Line("one");
	const int64 high = 9223372036854775807LL;
	node.actions = {Act("set_local", "up", high), Act("add_local", "up", 1), Act("set_local", "down", -high),
	                Act("add_local", "down", -high), Act("set_local", "name", 0)};
	node.actions.back().value = FDialogValue::Text("Sam");
	node.actions.push_back(Act("add_local", "name", 1));
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {node}));
	TestEqual(TEXT("top"), manager.GetLocal(session, "up").number, high);
	TestEqual(TEXT("bottom"), manager.GetLocal(session, "down").number, -high - 1);
	TestEqual(TEXT("text is left alone"), manager.GetLocal(session, "name").text, std::string("Sam"));
	return true;
}

DIALOG_TEST(LongChainTest, "Variable.T070_LongActionChain")
{
	std::vector<FDialogNode> nodes;
	for (int32 i = 0; i < 20000; ++i)
	{
		FDialogNode node = Line("n" + std::to_string(i));
		node.actionOnly = true;
		node.actions = {Act("add_local", "steps", 1)};
		nodes.push_back(node);
	}
	nodes.push_back(Line("end"));
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", nodes));
	TestEqual(TEXT("arrived"), NodeId(manager, session), std::string("end"));
	TestEqual(TEXT("every node ran"), manager.GetLocal(session, "steps").number, int64{20000});
	return true;
}
