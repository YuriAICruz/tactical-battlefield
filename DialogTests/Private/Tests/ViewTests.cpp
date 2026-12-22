// UI and presentation: expected tests 81-90.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
struct FUi : IDialogPresenter
{
	std::map<uint32, FDialogView> windows;
	int32 presented = 0;
	int32 hidden = 0;

	void Present(uint32 session, const FDialogView& view) override
	{
		windows[session] = view;
		++presented;
	}

	void Hide(uint32 session) override
	{
		windows.erase(session);
		++hidden;
	}
};

FDialogSpeaker Face(const std::string& id, EDialogSlot slot)
{
	FDialogSpeaker speaker;
	speaker.id = id;
	speaker.portraits = {{"", id + "_face"}};
	speaker.slot = slot;
	return speaker;
}
}

DIALOG_TEST(PresenterTest, "View.T081_T082_WindowShownAndHidden")
{
	FUi ui;
	FDialogManager manager;
	manager.SetPresenter(&ui);
	manager.Register(Dialog("a", {Line("one")}));
	const FDialogSessionId session = manager.Create("a");
	TestTrue(TEXT("nothing before the start"), ui.windows.empty());
	TestFalse(TEXT("view hidden"), manager.GetView(session).windowVisible);
	manager.Start(session);
	TestEqual(TEXT("shown"), ui.windows.at(session).nodeId, std::string("one"));
	manager.Tick(1.0f);
	TestEqual(TEXT("told once"), ui.presented, 1);
	manager.Next(session);
	TestTrue(TEXT("hidden"), ui.windows.empty());
	manager.Remove(session);
	TestEqual(TEXT("hidden once"), ui.hidden, 1);

	const FDialogSessionId other = manager.Create("a");
	manager.Start(other);
	manager.Remove(other);
	TestEqual(TEXT("removing hides"), ui.hidden, 2);
	return true;
}

DIALOG_TEST(PortraitToggleTest, "View.T083_PortraitHiddenWithoutTheText")
{
	FUi ui;
	FDialogManager manager;
	manager.SetPresenter(&ui);
	manager.RegisterSpeaker(Face("captain", EDialogSlot::Left));
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	TestTrue(TEXT("hide"), manager.SetPortraitVisible(session, false));
	TestFalse(TEXT("no portrait"), ui.windows.at(session).portraitVisible);
	TestEqual(TEXT("text stays"), ui.windows.at(session).lines.front(), std::string("text_one"));
	manager.SetPortraitVisible(session, true);
	TestTrue(TEXT("back"), ui.windows.at(session).portraitVisible);
	return true;
}

DIALOG_TEST(LayoutTest, "View.T084_T085_T086_LayoutPositionAlignment")
{
	FDialogDefinition definition = Dialog("a", {Line("one")});
	definition.window.layout = "letter";
	definition.window.anchor = EDialogAnchor::Top;
	definition.window.x = 2;
	definition.window.y = 3;
	definition.window.align = EDialogAlign::Center;
	FDialogManager manager;
	const FDialogSessionId session = Run(manager, definition);
	const FDialogWindow window = manager.GetView(session).window;
	TestEqual(TEXT("layout"), window.layout, std::string("letter"));
	TestEqual(TEXT("anchor"), window.anchor, EDialogAnchor::Top);
	TestEqual(TEXT("x"), window.x, 2);
	TestEqual(TEXT("y"), window.y, 3);
	TestEqual(TEXT("align"), window.align, EDialogAlign::Center);
	return true;
}

DIALOG_TEST(ResizeTest, "View.T087_Resizing")
{
	FTexts texts;
	texts.entries = {{"text_one", "one two three four five"}};
	FDialogManager manager;
	manager.SetTextSource(&texts);
	manager.SetPageSize(40, 0);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one")}));
	FDialogWindow narrow;
	narrow.columns = 9;
	narrow.rows = 2;
	TestTrue(TEXT("resize"), manager.SetWindow(session, narrow));
	TestEqual(TEXT("pages"), manager.GetView(session).pageCount, 2);
	manager.Next(session);
	narrow.align = EDialogAlign::Right;
	manager.SetWindow(session, narrow);
	TestEqual(TEXT("moving keeps the page"), manager.GetView(session).page, 1);
	manager.SetWindow(session, FDialogWindow());
	TestEqual(TEXT("back to the manager's size"), manager.GetView(session).window.columns, 40);
	TestEqual(TEXT("one page"), manager.GetView(session).pageCount, 1);
	TestFalse(TEXT("unknown"), manager.SetWindow(99, narrow));
	return true;
}

DIALOG_TEST(IndicatorTest, "View.T088_T089_Indicators")
{
	FDialogNode ask = Line("two");
	ask.choices = {Choice("yes", "")};
	FDialogManager manager;
	manager.SetTextSpeed(1.0f);
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), ask}));
	TestFalse(TEXT("not while revealing"), manager.GetView(session).moreIndicator);
	manager.Confirm(session);
	TestTrue(TEXT("more"), manager.GetView(session).moreIndicator);
	TestFalse(TEXT("no choice"), manager.GetView(session).choiceIndicator);
	manager.Confirm(session);
	manager.Confirm(session);
	TestTrue(TEXT("choose"), manager.GetView(session).choiceIndicator);
	TestFalse(TEXT("not more"), manager.GetView(session).moreIndicator);

	const FDialogSessionId last = Run(manager, Dialog("b", {Line("one")}));
	manager.Confirm(last);
	TestFalse(TEXT("nothing after the last line"), manager.GetView(last).moreIndicator);
	return true;
}

DIALOG_TEST(SpeakerChangeTest, "View.T090_UpdatesWithTheSpeaker")
{
	FUi ui;
	FDialogManager manager;
	manager.SetPresenter(&ui);
	manager.RegisterSpeaker(Face("captain", EDialogSlot::Left));
	manager.RegisterSpeaker(Face("aldo", EDialogSlot::Right));
	const FDialogSessionId session = Run(manager, Dialog("a", {Line("one"), Line("two", "aldo")}));
	manager.Next(session);
	TestEqual(TEXT("portrait"), ui.windows.at(session).portraitId, std::string("aldo_face"));
	TestEqual(TEXT("side"), ui.windows.at(session).slot, EDialogSlot::Right);
	manager.NotifyUnavailable("aldo");
	TestFalse(TEXT("gone"), ui.windows.at(session).portraitVisible);
	return true;
}
