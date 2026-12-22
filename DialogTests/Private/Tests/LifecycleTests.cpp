// Session rules, locks, interaction, auto advance, skip and suspend: expected tests 91-106, 108 and 110.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
struct FLocks : IDialogLocks
{
	std::map<uint64, std::string> held;
	uint64 last = 0;

	uint64 Acquire(uint32, const FName& reason) override
	{
		held[++last] = reason;
		return last;
	}

	void Release(uint64 token) override { held.erase(token); }

	int32 Count(const std::string& reason) const
	{
		int32 count = 0;
		for (const auto& [token, name] : held)
		{
			count += name == reason ? 1 : 0;
		}
		return count;
	}
};

FDialogDefinition Locking()
{
	FDialogDefinition definition = Dialog("a", {Line("one"), Line("two")});
	definition.lockMovement = true;
	definition.pausedSystems = {"ai", "clock"};
	return definition;
}
}

DIALOG_TEST(ExclusiveTest, "Lifecycle.T091_T092_ExclusivePerActor")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId first = manager.Create("a", "hero");
	const FDialogSessionId second = manager.Create("a", "hero");
	manager.Start(first);
	TestTrue(TEXT("allowed by default"), manager.Start(second));
	manager.SetExclusive(true);
	const FDialogSessionId third = manager.Create("a", "hero");
	TestFalse(TEXT("one per actor"), manager.Start(third));
	TestTrue(TEXT("another actor"), manager.Start(manager.Create("a", "aldo")));
	manager.Next(first);
	manager.Next(second);
	TestTrue(TEXT("free again"), manager.Start(third));
	return true;
}

DIALOG_TEST(LockTest, "Lifecycle.T093_T094_T096_T097_LocksWhileActive")
{
	FLocks locks;
	FDialogManager manager;
	manager.SetLocks(&locks);
	const FDialogSessionId session = Run(manager, Locking());
	TestEqual(TEXT("movement"), locks.Count("movement"), 1);
	TestEqual(TEXT("ai paused"), locks.Count("ai"), 1);
	TestEqual(TEXT("clock paused"), locks.Count("clock"), 1);
	manager.Next(session);
	manager.Next(session);
	TestTrue(TEXT("all released at the end"), locks.held.empty());

	const FDialogSessionId cancelled = Run(manager, Locking());
	manager.Cancel(cancelled);
	TestTrue(TEXT("released on cancel"), locks.held.empty());
	const FDialogSessionId removed = Run(manager, Locking());
	manager.Remove(removed);
	TestTrue(TEXT("released on remove"), locks.held.empty());
	return true;
}

DIALOG_TEST(OwnLockTest, "Lifecycle.T095_OthersKeepTheirLock")
{
	FLocks locks;
	const uint64 cutscene = locks.Acquire(0, "movement");
	FDialogManager manager;
	manager.SetLocks(&locks);
	const FDialogSessionId session = Run(manager, Locking());
	manager.Skip(session);
	TestEqual(TEXT("still locked by the other"), locks.Count("movement"), 1);
	TestTrue(TEXT("its token"), locks.held.count(cutscene) == 1);
	return true;
}

DIALOG_TEST(LockEdgeTest, "Lifecycle.T095_T091_PortChangeAndQueuedInteract")
{
	FLocks first;
	FLocks second;
	const uint64 cutscene = second.Acquire(0, "movement");
	FDialogManager manager;
	manager.SetLocks(&first);
	const FDialogSessionId session = Run(manager, Locking());
	manager.SetLocks(&second);
	manager.Cancel(session);
	TestTrue(TEXT("released where taken"), first.held.empty());
	TestTrue(TEXT("the other lock stays"), second.held.count(cutscene) == 1);

	manager.SetExclusive(true);
	manager.Register(Dialog("greet", {Line("hello")}));
	manager.BindInteraction("aldo", "greet");
	std::vector<FDialogSessionId> asked;
	manager.Subscribe([&](const FDialogEvent& event) {
		if (event.dialogId == "a" && event.type == EDialogEvent::LineShown)
		{
			asked.push_back(manager.Interact("aldo", "hero"));
			asked.push_back(manager.Interact("aldo", "hero"));
		}
	});
	Run(manager, Dialog("a", {Line("one")}));
	TestTrue(TEXT("first accepted"), asked[0] != 0);
	TestEqual(TEXT("second refused"), asked[1], FDialogSessionId{0});
	TestEqual(TEXT("first runs"), manager.GetState(asked[0]), EDialogState::Showing);
	return true;
}

DIALOG_TEST(InteractionTest, "Lifecycle.T098_T099_T100_Interaction")
{
	FWorld world;
	FDialogManager manager;
	manager.SetWorld(&world);
	manager.Register(Dialog("greet", {Line("hello")}));
	manager.Register(Dialog("read", {Line("sign", "")}));
	TestTrue(TEXT("npc"), manager.BindInteraction("aldo", "greet"));
	TestTrue(TEXT("object"), manager.BindInteraction("signpost", "read"));
	TestEqual(TEXT("npc starts"), NodeId(manager, manager.Interact("aldo", "hero")), std::string("hello"));
	TestEqual(TEXT("object starts"), NodeId(manager, manager.Interact("signpost")), std::string("sign"));
	TestEqual(TEXT("nothing bound"), manager.Interact("rock"), FDialogSessionId{0});
	world.gone = {"aldo"};
	TestEqual(TEXT("unavailable target"), manager.Interact("aldo"), FDialogSessionId{0});
	world.gone = {};
	manager.SetExclusive(true);
	TestEqual(TEXT("busy actor"), manager.Interact("aldo", "hero"), FDialogSessionId{0});
	TestTrue(TEXT("unbind"), manager.BindInteraction("aldo", ""));
	TestEqual(TEXT("unbound"), manager.Interact("aldo"), FDialogSessionId{0});
	return true;
}

DIALOG_TEST(AutoAdvanceTest, "Lifecycle.T101_T102_AutoAndManual")
{
	FDialogDefinition definition = Dialog("a", {Line("auto"), Line("manual")});
	definition.nodes[0].autoSeconds = 2.0f;
	FDialogManager manager;
	manager.SetTextSpeed(8.0f);
	const FDialogSessionId session = Run(manager, definition);
	manager.Tick(10.0f); // reveals the text
	manager.Tick(1.5f);
	TestEqual(TEXT("delay not over"), NodeId(manager, session), std::string("auto"));
	manager.Tick(0.5f);
	TestEqual(TEXT("moved on"), NodeId(manager, session), std::string("manual"));
	manager.Tick(10.0f);
	manager.Tick(100.0f);
	TestEqual(TEXT("waits for the player"), NodeId(manager, session), std::string("manual"));
	return true;
}

DIALOG_TEST(SkipTest, "Lifecycle.T103_T104_Skip")
{
	FDialogNode first = Line("one");
	first.actions = {Act("set_global", "seen", 1)};
	FDialogNode second = Line("two");
	second.actions = {Act("set_global", "told", 1)};
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("go", "")};
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {first, second, ask}));
	TestTrue(TEXT("skip"), manager.Skip(session));
	TestEqual(TEXT("stops at the choice"), NodeId(manager, session), std::string("ask"));
	TestEqual(TEXT("actions still ran"), manager.GetGlobal("told").number, int64{1});
	manager.Choose(session, 0);
	TestFalse(TEXT("nothing to skip"), manager.Skip(session));

	FDialogDefinition locked = Dialog("b", {Line("one"), Line("two")});
	locked.skippable = false;
	const FDialogSessionId kept = Run(manager, locked);
	TestFalse(TEXT("cannot be skipped"), manager.Skip(kept));
	TestEqual(TEXT("still there"), NodeId(manager, kept), std::string("one"));
	return true;
}

DIALOG_TEST(SuspendTest, "Lifecycle.T105_T106_InterruptAndResume")
{
	FLocks locks;
	FDialogManager manager;
	manager.SetLocks(&locks);
	manager.SetExclusive(true);
	manager.Register(Locking());
	manager.Register(Dialog("alarm", {Line("run")}));
	const FDialogSessionId session = manager.Create("a", "hero");
	manager.Start(session);
	manager.Next(session);

	TestTrue(TEXT("interrupted"), manager.Suspend(session));
	TestFalse(TEXT("hidden"), manager.GetView(session).windowVisible);
	TestTrue(TEXT("unlocked"), locks.held.empty());
	TestFalse(TEXT("no input"), manager.Next(session));
	const FDialogSessionId alarm = manager.Create("alarm", "hero");
	TestTrue(TEXT("the scripted event talks"), manager.Start(alarm));
	TestFalse(TEXT("not while the other runs"), manager.Resume(session));
	manager.Next(alarm);
	TestTrue(TEXT("resumed"), manager.Resume(session));
	TestEqual(TEXT("same line"), NodeId(manager, session), std::string("two"));
	TestEqual(TEXT("locked again"), locks.Count("movement"), 1);
	TestFalse(TEXT("only once"), manager.Resume(session));
	manager.Suspend(session);
	TestTrue(TEXT("can be given up"), manager.Cancel(session));
	return true;
}

DIALOG_TEST(SuspendedWaitTest, "Lifecycle.T106_ActionEndsWhileSuspended")
{
	FDialogNode node = Line("one");
	node.actions = {Act("animate", "bow")};
	node.actions[0].wait = true;
	FActions actions;
	FDialogManager manager;
	manager.SetActions(&actions);
	const FDialogSessionId session = Run(manager, Dialog("a", {node}));
	manager.Suspend(session);
	TestTrue(TEXT("accepted"), manager.Complete(actions.tokens.back()));
	TestEqual(TEXT("still aside"), manager.GetState(session), EDialogState::Suspended);
	manager.Resume(session);
	TestEqual(TEXT("goes on"), NodeId(manager, session), std::string("one"));
	return true;
}

DIALOG_TEST(SpeakersInARowTest, "Lifecycle.T108_ConsecutiveSpeakers")
{
	FDialogManager manager;
	const FDialogSessionId session =
		Run(manager, Dialog("a", {Line("one"), Line("two", "aldo"), Line("three", "mira")}));
	std::string speakers;
	while (manager.GetState(session) == EDialogState::Showing)
	{
		speakers += manager.GetView(session).speakerId + " ";
		manager.Next(session);
	}
	TestEqual(TEXT("in order"), speakers, std::string("captain aldo mira "));
	return true;
}

DIALOG_TEST(ScriptedTest, "Lifecycle.T110_PlaysWithoutThePlayer")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("no", ""), Choice("yes", "last")};
	ask.defaultChoice = 1;
	FDialogDefinition definition = Dialog("a", {Line("one"), ask, Line("last")});
	definition.scripted = true;
	definition.cancelPolicy = EDialogCancelPolicy::Ignore;
	FDialogManager manager;
	manager.SetAutoDelay(1.0f);
	const FDialogSessionId session = Run(manager, definition);
	TestFalse(TEXT("input ignored"), manager.Press(session, EDialogCommand::Confirm));
	manager.Tick(1.0f);
	TestEqual(TEXT("line"), NodeId(manager, session), std::string("ask"));
	manager.Tick(1.0f);
	TestEqual(TEXT("default choice"), NodeId(manager, session), std::string("last"));
	manager.Tick(1.0f);
	TestEqual(TEXT("finished"), manager.GetState(session), EDialogState::Finished);
	return true;
}
