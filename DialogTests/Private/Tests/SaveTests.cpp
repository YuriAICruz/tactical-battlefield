// Save, restore and isolation: expected tests 117, 118 and 120 (119, data files, is the game's part).
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
FDialogDefinition Story()
{
	FDialogNode intro = Line("intro");
	intro.actions = {Act("reward", "gold", 1)};
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("left", "end"), Choice("right", "end")};
	return Dialog("story", {intro, ask, Line("end")});
}
}

DIALOG_TEST(SaveTest, "Save.T117_OnlyWhenEnabled")
{
	FDialogManager manager;
	manager.Register(Story());
	const FDialogSessionId session = manager.Create("story", "hero");
	FDialogSnapshot snapshot;
	TestFalse(TEXT("not started"), manager.Save(session, snapshot));
	manager.Start(session);
	manager.SetSavingEnabled(false);
	TestFalse(TEXT("disabled"), manager.Save(session, snapshot));
	manager.SetSavingEnabled(true);
	TestTrue(TEXT("saved"), manager.Save(session, snapshot));
	TestEqual(TEXT("dialogue"), snapshot.dialogId, std::string("story"));
	TestEqual(TEXT("node"), snapshot.nodeId, std::string("intro"));
	TestEqual(TEXT("actor"), snapshot.actorId, std::string("hero"));
	manager.Cancel(session);
	TestFalse(TEXT("over"), manager.Save(session, snapshot));
	return true;
}

DIALOG_TEST(RestoreTest, "Save.T118_Restore")
{
	FActions actions;
	FTexts texts;
	texts.entries = {{"text_ask", "which way now"}};
	FDialogSnapshot snapshot;
	FDialogShared shared;
	{
		FDialogManager manager;
		manager.SetActions(&actions);
		manager.SetTextSource(&texts);
		manager.SetTextSpeed(4.0f);
		const FDialogSessionId session = Run(manager, Story());
		manager.SetLocal(session, "name", FDialogValue::Text("Ann"));
		manager.SetGlobal("day", FDialogValue::Number(3));
		manager.Confirm(session);
		manager.Confirm(session);
		manager.Tick(1.0f);
		TestTrue(TEXT("save"), manager.Save(session, snapshot));
		shared = manager.SaveShared();
	}

	FDialogManager loaded;
	loaded.SetActions(&actions);
	loaded.SetTextSource(&texts);
	loaded.SetTextSpeed(4.0f);
	loaded.Register(Story());
	loaded.RestoreShared(shared);
	const FDialogSessionId session = loaded.Restore(snapshot);
	TestEqual(TEXT("node"), NodeId(loaded, session), std::string("ask"));
	TestEqual(TEXT("reveal progress"), loaded.GetView(session).lines.front(), std::string("whic"));
	TestEqual(TEXT("local"), loaded.GetLocal(session, "name").text, std::string("Ann"));
	TestEqual(TEXT("global"), loaded.GetGlobal("day").number, int64{3});
	TestEqual(TEXT("actions not repeated"), actions.calls.size(), size_t{1});
	loaded.Tick(10.0f);
	loaded.Choose(session, 1);
	TestEqual(TEXT("goes on"), NodeId(loaded, session), std::string("end"));

	snapshot.nodeId = "removed";
	TestEqual(TEXT("unknown node"), loaded.Restore(snapshot), FDialogSessionId{0});
	snapshot.dialogId = "removed";
	TestEqual(TEXT("unknown dialogue"), loaded.Restore(snapshot), FDialogSessionId{0});
	return true;
}

DIALOG_TEST(RestoreWaitTest, "Save.T118_RestoreWaitingAndSuspended")
{
	FDialogNode node = Line("one");
	node.actions = {Act("animate", "bow"), Act("sound", "bell")};
	node.actions[0].wait = true;
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("go", "last")};
	ask.choices[0].actions = {Act("walk", "door"), Act("sound", "door")};
	ask.choices[0].actions[0].wait = true;
	const FDialogDefinition definition = Dialog("a", {node, ask, Line("last")});

	FActions actions;
	FDialogManager manager;
	manager.SetActions(&actions);
	FDialogSessionId session = Run(manager, definition);
	FDialogSnapshot snapshot;
	TestTrue(TEXT("save while waiting"), manager.Save(session, snapshot));
	actions.calls.clear();
	session = manager.Restore(snapshot);
	TestEqual(TEXT("counts as done"), NodeId(manager, session), std::string("one"));
	TestEqual(TEXT("only the rest runs"), actions.calls.size(), size_t{1});

	manager.Next(session);
	manager.Choose(session, 0);
	TestTrue(TEXT("save in a choice"), manager.Save(session, snapshot));
	actions.calls.clear();
	session = manager.Restore(snapshot);
	TestEqual(TEXT("choice finished"), NodeId(manager, session), std::string("last"));
	TestEqual(TEXT("rest of the choice"), actions.calls.size(), size_t{1});

	manager.Suspend(session);
	manager.Save(session, snapshot);
	session = manager.Restore(snapshot);
	TestEqual(TEXT("still suspended"), manager.GetState(session), EDialogState::Suspended);
	manager.Resume(session);
	TestEqual(TEXT("resumes"), NodeId(manager, session), std::string("last"));
	return true;
}

DIALOG_TEST(RestoreEdgeTest, "Save.T118_ChangedGameAndBadValues")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("go", "")};
	ask.choices[0].conditions = {When("global", "open", EDialogCompare::Equal, 1)};
	FDialogNode closed = Line("closed");
	FDialogNode stuck = ask;
	ask.fallback = "closed";

	FDialogManager manager;
	manager.SetGlobal("open", FDialogValue::Number(1));
	FDialogSessionId session = Run(manager, Dialog("a", {ask, closed}));
	manager.SetInputEnabled(session, false);
	FDialogSnapshot snapshot;
	manager.Save(session, snapshot);
	FDialogSessionId restored = manager.Restore(snapshot);
	TestFalse(TEXT("input stays off"), manager.Press(restored, EDialogCommand::Confirm));
	manager.SetGlobal("open", FDialogValue::Number(0));
	restored = manager.Restore(snapshot);
	TestEqual(TEXT("fallback"), NodeId(manager, restored), std::string("closed"));

	manager.Suspend(session);
	TestTrue(TEXT("resume"), manager.Resume(session));
	TestEqual(TEXT("fallback on resume"), NodeId(manager, session), std::string("ask"));

	snapshot.choice = -2;
	TestEqual(TEXT("bad choice value"), manager.Restore(snapshot), FDialogSessionId{0});

	manager.Register(Dialog("a", {stuck, closed}));
	snapshot.choice = -1;
	restored = manager.Restore(snapshot);
	TestEqual(TEXT("nothing to pick"), manager.GetState(restored), EDialogState::Cancelled);
	return true;
}

DIALOG_TEST(IsolationTest, "Save.T120_SessionsDoNotInterfere")
{
	FDialogNode ask = Line("ask");
	ask.actions = {Act("add_local", "visits", 1)};
	ask.choices = {Choice("again", "ask"), Choice("bye", "")};
	FDialogManager manager;
	manager.SetTextSpeed(10.0f);
	manager.Register(Dialog("a", {ask}));
	const FDialogSessionId one = manager.Create("a");
	const FDialogSessionId two = manager.Create("a");
	manager.Start(one);
	manager.Start(two);
	manager.Confirm(one);
	manager.Choose(one, 0);
	manager.SetLocal(one, "name", FDialogValue::Text("Ann"));
	manager.Cancel(one);
	TestEqual(TEXT("own counter"), manager.GetLocal(two, "visits").number, int64{1});
	TestEqual(TEXT("own variables"), manager.GetLocal(two, "name").text, std::string());
	TestEqual(TEXT("still running"), manager.GetState(two), EDialogState::Choosing);
	TestEqual(TEXT("own reveal"), manager.GetView(two).lines.front(), std::string());
	TestEqual(TEXT("own selection"), manager.GetView(two).choices.size(), size_t{0});
	return true;
}
