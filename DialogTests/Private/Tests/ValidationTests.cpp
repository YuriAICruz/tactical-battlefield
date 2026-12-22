// Validation: expected tests 9, 60, 111-113, 115.
#include "DialogTestsHelper.h"

using namespace DialogTest;

DIALOG_TEST(BlankLineTest, "Validation.T009_BlankLines")
{
	for (const char* text : {"", "  \t\n"})
	{
		FDialogNode blank = Line("one");
		blank.textId = text;
		TestTrue(TEXT("rejected"), ValidateDialog(Dialog("a", {blank})).HasError(EDialogIssue::BlankText));
		blank.actionOnly = true;
		TestTrue(TEXT("action-only is fine"), ValidateDialog(Dialog("a", {blank})).IsValid());
	}
	return true;
}

DIALOG_TEST(StructureTest, "Validation.T111_DefinitionsAreChecked")
{
	TestTrue(TEXT("no nodes"), ValidateDialog(Dialog("a", {})).HasError(EDialogIssue::NoNodes));
	TestTrue(TEXT("no dialogue id"), ValidateDialog(Dialog("", {Line("one")})).HasError(EDialogIssue::EmptyId));
	TestTrue(TEXT("no node id"), ValidateDialog(Dialog("a", {Line("")})).HasError(EDialogIssue::EmptyId));
	TestTrue(TEXT("duplicate"),
	         ValidateDialog(Dialog("a", {Line("one"), Line("one")})).HasError(EDialogIssue::DuplicateNode));

	FDialogManager manager;
	TestFalse(TEXT("not registered"), manager.Register(Dialog("a", {})).IsValid());
	TestFalse(TEXT("unknown"), manager.HasDialog("a"));
	return true;
}

DIALOG_TEST(LoopWithoutExitTest, "Validation.T112_CircularReferences")
{
	FDialogNode first = Line("one");
	first.next = "two";
	FDialogNode second = Line("two");
	second.next = "one";
	TestTrue(TEXT("endless"), ValidateDialog(Dialog("a", {first, second})).HasError(EDialogIssue::NoWayOut));

	FDialogNode ask = Line("ask");
	ask.choices = {Choice("again", "ask"), Choice("bye", "")};
	TestTrue(TEXT("a loop the player can leave"), ValidateDialog(Dialog("a", {ask})).IsValid());

	FDialogNode spin = Line("spin");
	spin.autoSeconds = 1.0f;
	spin.branches = {{{{"global", "done", EDialogCompare::Equal, FDialogValue::Number(0)}}, "spin"}};
	TestTrue(TEXT("no input needed"), ValidateDialog(Dialog("a", {spin})).HasError(EDialogIssue::AutoLoop));
	return true;
}

DIALOG_TEST(UnreachableTest, "Validation.T113_UnreachableNodes")
{
	FDialogNode first = Line("one");
	first.end = true;
	const FDialogReport report = ValidateDialog(Dialog("a", {first, Line("orphan")}));
	TestTrue(TEXT("still valid"), report.IsValid());
	TestTrue(TEXT("warned"), report.HasWarning(EDialogIssue::Unreachable));
	TestEqual(TEXT("which"), report.warnings.front().nodeId, std::string("orphan"));
	return true;
}

DIALOG_TEST(UnknownSpeakerTest, "Validation.T115_MissingSpeakerDefinition")
{
	const std::vector<FName> speakers{"captain"};
	const FDialogReport report = ValidateDialog(Dialog("a", {Line("one", "ghost")}), &speakers);
	TestTrue(TEXT("still valid"), report.IsValid());
	TestTrue(TEXT("warned"), report.HasWarning(EDialogIssue::UnknownSpeaker));
	TestTrue(TEXT("narration is fine"), ValidateDialog(Dialog("a", {Line("one", "")}), &speakers).warnings.empty());
	return true;
}

DIALOG_TEST(TargetsTest, "Validation.T111_EveryKindOfTargetIsChecked")
{
	FDialogNode byChoice = Line("one");
	byChoice.choices = {Choice("go", "missing")};
	FDialogNode byFallback = Line("one");
	byFallback.fallback = "missing";
	FDialogNode byBranch = Line("one");
	byBranch.branches = {{{}, "missing"}};
	for (const FDialogNode& node : {byChoice, byFallback, byBranch})
	{
		TestTrue(TEXT("unknown target"), ValidateDialog(Dialog("a", {node})).HasError(EDialogIssue::UnknownTarget));
	}
	return true;
}

DIALOG_TEST(AutomaticNodesTest, "Validation.T112_AutomaticNodes")
{
	FDialogNode menu = Line("menu");
	menu.actionOnly = true;
	menu.choices = {Choice("again", "menu"), Choice("bye", "")};
	TestTrue(TEXT("choices wait for the player"), ValidateDialog(Dialog("a", {menu})).IsValid());

	FDialogDefinition scripted = Dialog("a", {menu});
	scripted.scripted = true;
	TestTrue(TEXT("a scripted dialogue does not wait"), ValidateDialog(scripted).HasError(EDialogIssue::AutoLoop));

	// Long chains must not overflow the stack or take quadratic time.
	std::vector<FDialogNode> chain;
	for (int32 i = 0; i < 100000; ++i)
	{
		FDialogNode node = Line("n" + std::to_string(i));
		node.actionOnly = true;
		chain.push_back(node);
	}
	TestTrue(TEXT("long chain"), ValidateDialog(Dialog("a", chain)).IsValid());
	chain.back().next = "n0";
	const FDialogReport report = ValidateDialog(Dialog("a", chain));
	TestTrue(TEXT("long loop"), report.HasError(EDialogIssue::AutoLoop));
	TestTrue(TEXT("no way out"), report.HasError(EDialogIssue::NoWayOut));
	return true;
}

DIALOG_TEST(ReplaceTest, "Validation.T060_ReplacingADialogueKeepsRunningSessions")
{
	FDialogManager manager;
	const FDialogSessionId old = Run(manager, Dialog("a", {Line("one"), Line("two")}));
	TestTrue(TEXT("replaced"), manager.Register(Dialog("a", {Line("new")})).IsValid());
	const FDialogSessionId fresh = manager.Create("a");
	manager.Start(fresh);
	TestEqual(TEXT("new session, new graph"), NodeId(manager, fresh), std::string("new"));
	manager.Next(old);
	TestEqual(TEXT("running session, old graph"), NodeId(manager, old), std::string("two"));
	return true;
}

DIALOG_TEST(BadReferenceTest, "Validation.T060_BadReferenceKeepsTheSession")
{
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), Line("two")}));

	FDialogNode broken = Line("one");
	broken.next = "missing";
	TestTrue(TEXT("rejected"), manager.Register(Dialog("a", {broken})).HasError(EDialogIssue::UnknownTarget));
	TestTrue(TEXT("advance"), manager.Next(session));
	TestEqual(TEXT("the old graph still runs"), NodeId(manager, session), std::string("two"));
	return true;
}
