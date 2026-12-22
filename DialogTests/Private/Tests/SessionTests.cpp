// Sessions and flow: expected tests 1-10, 51, 52.
#include "DialogTestsHelper.h"

using namespace DialogTest;

DIALOG_TEST(CreateSessionTest, "Session.T001_CreateSession")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId session = manager.Create("a");
	TestTrue(TEXT("session id"), session != 0);
	TestEqual(TEXT("state"), manager.GetState(session), EDialogState::Created);
	TestEqual(TEXT("unknown dialogue"), manager.Create("nope"), FDialogSessionId{0});
	return true;
}

DIALOG_TEST(StartDialogTest, "Session.T002_StartExistingDialog")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId session = manager.Create("a");
	TestTrue(TEXT("starts"), manager.Start(session));
	TestFalse(TEXT("only once"), manager.Start(session));
	TestFalse(TEXT("unknown session"), manager.Start(session + 1));
	return true;
}

DIALOG_TEST(SingleLineTest, "Session.T003_SingleLine")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	const FDialogNode* node = manager.GetNode(session);
	TestNotNull(TEXT("node"), node);
	TestEqual(TEXT("text id"), node->textId, std::string("text_one"));
	return true;
}

DIALOG_TEST(MultipleLinesTest, "Session.T004_T005_ConsecutiveLines")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), Line("two"), Line("three")}));
	TestEqual(TEXT("first"), NodeId(manager, session), std::string("one"));
	TestTrue(TEXT("advance"), manager.Next(session));
	TestEqual(TEXT("second"), NodeId(manager, session), std::string("two"));
	TestTrue(TEXT("advance"), manager.Next(session));
	TestEqual(TEXT("third"), NodeId(manager, session), std::string("three"));
	return true;
}

DIALOG_TEST(FinishTest, "Session.T006_FinishAfterFinalLine")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	TestTrue(TEXT("advance"), manager.Next(session));
	TestEqual(TEXT("finished"), manager.GetState(session), EDialogState::Finished);
	TestNull(TEXT("no node"), manager.GetNode(session));
	return true;
}

DIALOG_TEST(NotStartedTest, "Session.T007_CannotAdvanceBeforeStart")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId session = manager.Create("a");
	TestFalse(TEXT("advance"), manager.Next(session));
	TestFalse(TEXT("choose"), manager.Choose(session, 0));
	TestEqual(TEXT("state"), manager.GetState(session), EDialogState::Created);
	return true;
}

DIALOG_TEST(AlreadyFinishedTest, "Session.T008_CannotAdvanceAfterFinish")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	manager.Next(session);
	TestFalse(TEXT("advance"), manager.Next(session));
	TestFalse(TEXT("restart"), manager.Start(session));
	TestTrue(TEXT("remove"), manager.Remove(session));
	TestEqual(TEXT("gone"), manager.GetState(session), EDialogState::None);
	return true;
}

DIALOG_TEST(IndependentStateTest, "Session.T010_SessionsKeepTheirOwnState")
{
	FDialogManager manager;
	manager.Register(Dialog("a", {Line("one"), Line("two")}));
	const FDialogSessionId first = manager.Create("a");
	const FDialogSessionId second = manager.Create("a");
	manager.Start(first);
	manager.Start(second);
	manager.Next(first);
	TestEqual(TEXT("first moved"), NodeId(manager, first), std::string("two"));
	TestEqual(TEXT("second did not"), NodeId(manager, second), std::string("one"));
	return true;
}

DIALOG_TEST(ExplicitNextTest, "Flow.T051_ExplicitNext")
{
	FDialogNode first = Line("one");
	first.next = "three";
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {first, Line("two"), Line("three")}));
	TestFalse(TEXT("no choice on a plain line"), manager.Choose(session, 0));
	manager.Next(session);
	TestEqual(TEXT("jumped"), NodeId(manager, session), std::string("three"));
	return true;
}

DIALOG_TEST(BranchesTest, "Flow.T051_T052_ChoiceGoesToItsNode")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("yes", "yes_node"), Choice("no", "no_node"), Choice("leave", "")};
	FDialogNode yes = Line("yes_node");
	yes.end = true;
	const FDialogDefinition definition = Dialog("a", {ask, yes, Line("no_node")});

	const char* expected[] = {"yes_node", "no_node"};
	for (int32 i = 0; i < 2; ++i)
	{
		FDialogManager manager;
		const FDialogSessionId session = Run(manager, definition);
		TestEqual(TEXT("choosing"), manager.GetState(session), EDialogState::Choosing);
		TestFalse(TEXT("cannot just advance"), manager.Next(session));
		TestFalse(TEXT("out of range"), manager.Choose(session, 3));
		TestFalse(TEXT("negative"), manager.Choose(session, -1));
		TestTrue(TEXT("choose"), manager.Choose(session, i));
		TestEqual(TEXT("target"), NodeId(manager, session), std::string(expected[i]));
		manager.Next(session);
		TestEqual(TEXT("branch ends"), manager.GetState(session), EDialogState::Finished);
	}

	FDialogManager manager;
	const FDialogSessionId session = Run(manager, definition);
	manager.Choose(session, 2);
	TestEqual(TEXT("empty target ends"), manager.GetState(session), EDialogState::Finished);
	return true;
}
