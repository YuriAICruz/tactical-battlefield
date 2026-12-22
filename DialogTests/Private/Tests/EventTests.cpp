// Events: expected tests 71-76, and calls made from listeners.
#include "DialogTestsHelper.h"

using namespace DialogTest;

DIALOG_TEST(EventOrderTest, "Event.T071_T072_T073_T075_Lifecycle")
{
	FDialogManager manager;
	FLog log;
	log.Watch(manager);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), Line("two")}));
	TestEqual(TEXT("start"), log.All(), std::string("start: line:one"));
	manager.Next(session);
	manager.Next(session);
	TestEqual(TEXT("all"), log.All(), std::string("start: line:one done:one line:two done:two finish:"));
	return true;
}

DIALOG_TEST(ChoiceEventTest, "Event.T074_ChoiceEvent")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("yes", "")};
	FDialogManager manager;
	FLog log;
	log.Watch(manager);
	const FDialogSessionId session = Run(manager, Dialog("a", {ask}));
	manager.Choose(session, 0);
	TestEqual(TEXT("events"), log.All(), std::string("start: line:ask done:ask choice:ask:yes finish:"));
	return true;
}

DIALOG_TEST(CancelEventTest, "Event.T076_CancelledEvent")
{
	FDialogManager manager;
	FLog log;
	log.Watch(manager);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	TestTrue(TEXT("cancel"), manager.Cancel(session));
	TestFalse(TEXT("only once"), manager.Cancel(session));
	TestEqual(TEXT("events"), log.All(), std::string("start: line:one cancel:"));
	return true;
}

DIALOG_TEST(ErrorEventTest, "Event.T050_ErrorEvents")
{
	FDialogNode ask = Line("ask");
	ask.choices = {Choice("no", "")};
	ask.choices[0].conditions = {When("global", "x", EDialogCompare::Equal, 1)};
	FTexts texts;
	FDialogManager manager;
	manager.SetTextSource(&texts);
	FLog log;
	log.Watch(manager);
	Run(manager, Dialog("a", {ask}));
	TestEqual(TEXT("nothing to pick"), log.All(), std::string("start: error:ask cancel:"));
	log.events.clear();
	Run(manager, Dialog("b", {Line("one")}));
	TestEqual(TEXT("missing text"), log.All(), std::string("start: error:one line:one"));
	return true;
}

DIALOG_TEST(ListenerCallsTest, "Event.T075_CallsFromListenersAreQueued")
{
	FDialogManager manager;
	FLog log;
	uint32 driver = 0;
	driver = manager.Subscribe([&](const FDialogEvent& event) {
		if (event.type == EDialogEvent::LineShown)
		{
			TestTrue(TEXT("accepted"), manager.Next(event.session));
			TestEqual(TEXT("not run yet"), manager.GetState(event.session), EDialogState::Showing);
		}
		if (event.type == EDialogEvent::Finished)
		{
			manager.Remove(event.session);
		}
	});
	log.Watch(manager);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), Line("two")}));
	TestEqual(TEXT("ran in order"), log.All(), std::string("start: line:one done:one line:two done:two finish:"));
	TestEqual(TEXT("removed afterwards"), manager.GetState(session), EDialogState::None);
	TestTrue(TEXT("unsubscribe"), manager.Unsubscribe(driver));
	TestFalse(TEXT("once"), manager.Unsubscribe(driver));
	TestEqual(TEXT("no empty listener"), manager.Subscribe(nullptr), uint32{0});
	return true;
}
