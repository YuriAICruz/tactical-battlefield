// Actions: expected tests 77-80, 109 and 116.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
std::string Joined(const std::vector<std::string>& values)
{
	std::string all;
	for (const std::string& value : values)
	{
		all += (all.empty() ? "" : " ") + value;
	}
	return all;
}
}

DIALOG_TEST(GameActionsTest, "Action.T077_T078_T079_T080_InOrder")
{
	FDialogNode node = Line("one");
	node.actions = {Act("set_global", "met", 1), Act("quest_start", "ford"), Act("item_give", "potion", 2),
	                Act("set_local", "x", 3)};
	FActions actions;
	FDialogManager manager;
	manager.SetActions(&actions);
	const FDialogSessionId session = Run(manager, Dialog("a", {node}));
	TestEqual(TEXT("variable"), manager.GetGlobal("met").number, int64{1});
	TestEqual(TEXT("game actions in order"), Joined(actions.calls), std::string("quest_start:ford:0 item_give:potion:2"));
	TestEqual(TEXT("the rest ran"), manager.GetLocal(session, "x").number, int64{3});
	return true;
}

DIALOG_TEST(WaitTest, "Action.T109_WaitForAnAnimation")
{
	FDialogNode node = Line("one");
	node.actions = {Act("animate", "bow"), Act("sound", "bell")};
	node.actions[0].wait = true;
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("go", "")};
	ask.choices[0].actions = {Act("walk", "door")};
	ask.choices[0].actions[0].wait = true;

	FActions actions;
	FDialogManager manager;
	manager.SetActions(&actions);
	const FDialogSessionId session = Run(manager, Dialog("a", {node, ask}));
	TestEqual(TEXT("waiting"), manager.GetState(session), EDialogState::Waiting);
	TestFalse(TEXT("no window"), manager.GetView(session).windowVisible);
	TestFalse(TEXT("no advance"), manager.Next(session));
	TestEqual(TEXT("later actions held back"), Joined(actions.calls), std::string("animate:bow:0"));
	TestFalse(TEXT("wrong token"), manager.Complete(12345));
	TestTrue(TEXT("done"), manager.Complete(actions.tokens.back()));
	TestEqual(TEXT("line shown"), NodeId(manager, session), std::string("one"));
	TestEqual(TEXT("then the rest"), Joined(actions.calls), std::string("animate:bow:0 sound:bell:0"));
	TestFalse(TEXT("token used up"), manager.Complete(actions.tokens.back()));

	manager.Next(session);
	manager.Choose(session, 0);
	TestEqual(TEXT("choice waits"), manager.GetState(session), EDialogState::Waiting);
	manager.Complete(actions.tokens.back());
	TestEqual(TEXT("finished"), manager.GetState(session), EDialogState::Finished);
	return true;
}

DIALOG_TEST(CompleteAtOnceTest, "Action.T109_CompletedInsideExecute")
{
	struct FAtOnce : IDialogActions
	{
		FDialogManager* manager = nullptr;
		void Execute(uint32, const FDialogAction&, uint64 token) override { manager->Complete(token); }
	};
	FDialogNode node = Line("one");
	node.actions = {Act("animate", "bow")};
	node.actions[0].wait = true;
	FDialogManager manager;
	FAtOnce actions;
	actions.manager = &manager;
	manager.SetActions(&actions);
	const FDialogSessionId session = Run(manager, Dialog("a", {node}));
	TestEqual(TEXT("shown"), manager.GetState(session), EDialogState::Showing);
	return true;
}

DIALOG_TEST(OnceTest, "Action.T116_NoDuplicateOnRevisit")
{
	FDialogNode ask = Line("ask");
	ask.actions = {Act("reward", "gold", 1), Act("sound", "bell")};
	ask.actions[1].everyVisit = true;
	ask.choices = {Choice("again", "ask"), Choice("bye", "")};
	ask.choices[0].actions = {Act("add_local", "asked", 1)};
	FActions actions;
	FDialogManager manager;
	manager.SetActions(&actions);
	const FDialogSessionId session = Run(manager, Dialog("a", {ask}));
	manager.Choose(session, 0);
	manager.Choose(session, 0);
	TestEqual(TEXT("reward once, bell every time"), Joined(actions.calls),
	          std::string("reward:gold:1 sound:bell:0 sound:bell:0 sound:bell:0"));
	TestEqual(TEXT("choice action once"), manager.GetLocal(session, "asked").number, int64{1});
	return true;
}
