// Input and controls: expected tests 31-40.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
struct FPad
{
	FDialogManager manager;
	FDialogSessionId session = 0;

	explicit FPad(EDialogCancelPolicy cancel = EDialogCancelPolicy::Ignore)
	{
		manager.Bind("ui_accept", EDialogCommand::Confirm);
		manager.Bind("pad_a", EDialogCommand::Confirm);
		manager.Bind("ui_cancel", EDialogCommand::Cancel);
		manager.Bind("ui_down", EDialogCommand::Down);
		manager.Bind("pad_down", EDialogCommand::Down);
		FDialogDefinition definition = Dialog("a", {Line("one"), Line("two"), Line("three"), Line("four")});
		definition.cancelPolicy = cancel;
		session = Run(manager, definition);
	}

	std::string At() const { return NodeId(manager, session); }

	bool Tap(const char* action)
	{
		const bool handled = manager.PressAction(session, action);
		manager.ReleaseAction(session, action);
		return handled;
	}
};
}

DIALOG_TEST(ConfirmActionTest, "Input.T031_T032_T033_T034_BoundActionsAdvance")
{
	FPad pad;
	TestTrue(TEXT("keyboard"), pad.Tap("ui_accept"));
	TestEqual(TEXT("two"), pad.At(), std::string("two"));
	TestTrue(TEXT("gamepad"), pad.Tap("pad_a"));
	TestEqual(TEXT("three"), pad.At(), std::string("three"));
	return true;
}

DIALOG_TEST(RebindTest, "Input.T035_ConfigurableActions")
{
	FPad pad(EDialogCancelPolicy::Cancel);
	pad.manager.Unbind("ui_accept");
	TestFalse(TEXT("unbound"), pad.Tap("ui_accept"));
	pad.manager.Bind("enter", EDialogCommand::Confirm);
	TestTrue(TEXT("new binding"), pad.Tap("enter"));
	TestFalse(TEXT("needs a name"), pad.manager.Bind("", EDialogCommand::Confirm));
	TestTrue(TEXT("cancel"), pad.Tap("ui_cancel"));
	TestEqual(TEXT("cancelled"), pad.manager.GetState(pad.session), EDialogState::Cancelled);
	return true;
}

DIALOG_TEST(CancelPolicyTest, "Input.T035_CancelPolicy")
{
	FPad ignored;
	TestFalse(TEXT("ignored"), ignored.Tap("ui_cancel"));
	TestEqual(TEXT("still on"), ignored.At(), std::string("one"));
	FPad skipped(EDialogCancelPolicy::Skip);
	TestTrue(TEXT("skips"), skipped.Tap("ui_cancel"));
	TestEqual(TEXT("finished"), skipped.manager.GetState(skipped.session), EDialogState::Finished);
	return true;
}

DIALOG_TEST(MovementInputTest, "Input.T036_MovementInputDoesNotAdvance")
{
	FPad pad;
	TestFalse(TEXT("movement is not bound"), pad.Tap("move_down"));
	TestFalse(TEXT("cursor without choices"), pad.Tap("ui_down"));
	TestEqual(TEXT("same line"), pad.At(), std::string("one"));
	return true;
}

DIALOG_TEST(RepeatedEventTest, "Input.T037_RepeatedEventsDoNotSkip")
{
	FPad pad;
	pad.manager.PressAction(pad.session, "ui_accept");
	TestFalse(TEXT("still down"), pad.manager.PressAction(pad.session, "ui_accept"));
	TestFalse(TEXT("other key, same command"), pad.manager.PressAction(pad.session, "pad_a"));
	pad.manager.Tick(5.0f);
	TestEqual(TEXT("one step"), pad.At(), std::string("two"));
	pad.manager.ReleaseAction(pad.session, "ui_accept");
	pad.manager.PressAction(pad.session, "ui_accept");
	TestEqual(TEXT("after release"), pad.At(), std::string("three"));
	return true;
}

DIALOG_TEST(HoldRepeatTest, "Input.T038_HoldRepeats")
{
	FPad pad;
	pad.manager.SetRepeat(0.5f, 0.2f);
	pad.manager.PressAction(pad.session, "ui_accept");
	pad.manager.Tick(0.4f);
	TestEqual(TEXT("before the delay"), pad.At(), std::string("two"));
	pad.manager.Tick(0.2f);
	TestEqual(TEXT("first repeat"), pad.At(), std::string("three"));
	pad.manager.Tick(5.0f);
	TestEqual(TEXT("one step per tick"), pad.At(), std::string("four"));
	pad.manager.ReleaseAction(pad.session, "ui_accept");
	pad.manager.Tick(5.0f);
	TestEqual(TEXT("released"), pad.At(), std::string("four"));
	return true;
}

DIALOG_TEST(HoldAtChoiceTest, "Input.T038_HeldConfirmDoesNotAnswer")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("yes", ""), Choice("no", "")};
	FDialogManager manager;
	manager.SetRepeat(0.5f, 0.2f);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), ask}));
	manager.Press(session, EDialogCommand::Confirm);
	manager.Tick(1.0f);
	manager.Tick(1.0f);
	TestEqual(TEXT("still asking"), manager.GetState(session), EDialogState::Choosing);
	manager.Release(session, EDialogCommand::Confirm);
	manager.Press(session, EDialogCommand::Confirm);
	TestEqual(TEXT("a new press answers"), manager.GetState(session), EDialogState::Finished);
	return true;
}

DIALOG_TEST(RebindHeldTest, "Input.T035_RebindWhileHeld")
{
	FPad pad;
	pad.manager.SetRepeat(0.5f, 0.2f);
	pad.manager.PressAction(pad.session, "ui_accept");
	pad.manager.Unbind("ui_accept");
	pad.manager.Tick(1.0f);
	TestEqual(TEXT("no stuck key"), pad.At(), std::string("two"));
	pad.manager.Bind("ui_accept", EDialogCommand::Confirm);
	TestTrue(TEXT("works again"), pad.manager.PressAction(pad.session, "ui_accept"));
	return true;
}

DIALOG_TEST(DisabledInputTest, "Input.T039_T040_DisableAndRestore")
{
	FPad pad;
	TestTrue(TEXT("disable"), pad.manager.SetInputEnabled(pad.session, false));
	TestFalse(TEXT("ignored"), pad.Tap("ui_accept"));
	TestEqual(TEXT("same line"), pad.At(), std::string("one"));
	pad.manager.SetInputEnabled(pad.session, true);
	TestTrue(TEXT("back"), pad.Tap("ui_accept"));
	TestEqual(TEXT("advanced"), pad.At(), std::string("two"));
	TestFalse(TEXT("unknown session"), pad.manager.SetInputEnabled(99, true));
	return true;
}
