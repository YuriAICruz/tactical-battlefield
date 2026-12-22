// Speakers and portraits: expected tests 11-20.
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
FDialogSpeaker Speaker(const std::string& id, EDialogSlot slot = EDialogSlot::Left)
{
	FDialogSpeaker speaker;
	speaker.id = id;
	speaker.nameId = "name_" + id;
	speaker.portraits = {{"", id + "_face"}, {"angry", id + "_angry"}};
	speaker.slot = slot;
	return speaker;
}

struct FCast
{
	FTexts texts;
	FWorld world;
	FDialogManager manager;

	FCast()
	{
		texts.entries = {{"name_captain", "Captain Mara"}, {"name_aldo", "Aldo"}, {"name_hero", "Sam"}};
		manager.SetTextSource(&texts);
		manager.SetWorld(&world);
		manager.RegisterSpeaker(Speaker("captain"));
		manager.RegisterSpeaker(Speaker("aldo", EDialogSlot::Right));
		manager.RegisterSpeaker(Speaker("hero"));
	}
};
}

DIALOG_TEST(SpeakerNameTest, "Speaker.T011_T012_NameOrNarration")
{
	FCast cast;
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one"), Line("two", "")}));
	TestEqual(TEXT("name"), cast.manager.GetView(session).speakerName, std::string("Captain Mara"));
	cast.manager.Next(session);
	const FDialogView narration = cast.manager.GetView(session);
	TestTrue(TEXT("window"), narration.windowVisible);
	TestEqual(TEXT("no name"), narration.speakerName, std::string());
	TestFalse(TEXT("no portrait"), narration.portraitVisible);
	return true;
}

DIALOG_TEST(SeveralSpeakersTest, "Speaker.T013_T014_T015_SeveralSpeakers")
{
	FCast cast;
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one"), Line("two", "aldo"), Line("three")}));
	const char* speakers[] = {"captain", "aldo", "captain"};
	for (const char* speaker : speakers)
	{
		const FDialogView view = cast.manager.GetView(session);
		TestEqual(TEXT("speaker"), view.speakerId, std::string(speaker));
		TestEqual(TEXT("portrait"), view.portraitId, std::string(speaker) + "_face");
		cast.manager.Next(session);
	}
	return true;
}

DIALOG_TEST(NoPortraitTest, "Speaker.T016_SpeakerWithoutPortrait")
{
	FCast cast;
	FDialogSpeaker voice;
	voice.id = "voice";
	cast.manager.RegisterSpeaker(voice);
	TestFalse(TEXT("needs an id"), cast.manager.RegisterSpeaker(FDialogSpeaker()));
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one", "voice")}));
	const FDialogView view = cast.manager.GetView(session);
	TestEqual(TEXT("id as name"), view.speakerName, std::string("voice"));
	TestFalse(TEXT("no portrait"), view.portraitVisible);
	return true;
}

DIALOG_TEST(ExpressionTest, "Speaker.T017_Expression")
{
	FCast cast;
	FDialogNode angry = Line("two");
	angry.expression = "angry";
	FDialogNode unknown = Line("three");
	unknown.expression = "sleepy";
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one"), angry, unknown}));
	TestEqual(TEXT("default"), cast.manager.GetView(session).portraitId, std::string("captain_face"));
	cast.manager.Next(session);
	TestEqual(TEXT("angry"), cast.manager.GetView(session).portraitId, std::string("captain_angry"));
	cast.manager.Next(session);
	TestEqual(TEXT("unknown falls back"), cast.manager.GetView(session).portraitId, std::string("captain_face"));
	return true;
}

DIALOG_TEST(PortraitSlotTest, "Speaker.T018_PortraitPositions")
{
	FCast cast;
	FDialogNode centre = Line("three");
	centre.slot = EDialogSlot::Center;
	FDialogNode hidden = Line("four");
	hidden.slot = EDialogSlot::None;
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one"), Line("two", "aldo"), centre, hidden}));
	const EDialogSlot expected[] = {EDialogSlot::Left, EDialogSlot::Right, EDialogSlot::Center, EDialogSlot::None};
	for (const EDialogSlot slot : expected)
	{
		TestEqual(TEXT("slot"), cast.manager.GetView(session).slot, slot);
		cast.manager.Next(session);
	}
	return true;
}

DIALOG_TEST(PlayerSpeakerTest, "Speaker.T019_PlayerCharacterSpeaks")
{
	FCast cast;
	const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one", "hero")}));
	const FDialogView view = cast.manager.GetView(session);
	TestEqual(TEXT("name"), view.speakerName, std::string("Sam"));
	TestEqual(TEXT("portrait"), view.portraitId, std::string("hero_face"));
	return true;
}

DIALOG_TEST(SpeakerLeavesTest, "Speaker.T020_SpeakerBecomesUnavailable")
{
	{
		FCast cast;
		const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one")}));
		cast.manager.NotifyUnavailable("captain");
		const FDialogView view = cast.manager.GetView(session);
		TestEqual(TEXT("name kept"), view.speakerName, std::string("Captain Mara"));
		TestFalse(TEXT("portrait hidden"), view.portraitVisible);
	}
	{
		FCast cast;
		FDialogSpeaker captain = Speaker("captain");
		captain.onUnavailable = EDialogUnavailable::Cancel;
		cast.manager.RegisterSpeaker(captain);
		const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one")}));
		cast.manager.NotifyUnavailable("captain");
		TestEqual(TEXT("cancelled"), cast.manager.GetState(session), EDialogState::Cancelled);
		TestFalse(TEXT("window closed"), cast.manager.GetView(session).windowVisible);
	}
	{
		FCast cast;
		FDialogSpeaker captain = Speaker("captain");
		captain.onUnavailable = EDialogUnavailable::Jump;
		captain.unavailableNode = "gone";
		cast.manager.RegisterSpeaker(captain);
		cast.world.gone = {"captain"};
		FDialogNode first = Line("one");
		first.end = true;
		const FDialogSessionId session = Run(cast.manager, Dialog("a", {first, Line("gone", "aldo")}));
		TestEqual(TEXT("jumped on entry"), NodeId(cast.manager, session), std::string("gone"));
	}
	{
		// Two absent speakers that send each other back and forth.
		FCast cast;
		FDialogSpeaker captain = Speaker("captain");
		captain.onUnavailable = EDialogUnavailable::Jump;
		captain.unavailableNode = "two";
		FDialogSpeaker aldo = Speaker("aldo");
		aldo.onUnavailable = EDialogUnavailable::Jump;
		aldo.unavailableNode = "one";
		cast.manager.RegisterSpeaker(captain);
		cast.manager.RegisterSpeaker(aldo);
		cast.world.gone = {"captain", "aldo"};
		const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one"), Line("two", "aldo")}));
		TestEqual(TEXT("gives up"), cast.manager.GetState(session), EDialogState::Cancelled);
	}
	{
		// Without a world, the notice is remembered for later lines.
		FCast cast;
		const FDialogSessionId session = Run(cast.manager, Dialog("a", {Line("one", "aldo"), Line("two")}));
		cast.manager.NotifyUnavailable("captain");
		cast.manager.Next(session);
		TestFalse(TEXT("still gone"), cast.manager.GetView(session).portraitVisible);
		cast.manager.NotifyAvailable("captain");
		const FDialogSessionId again = Run(cast.manager, Dialog("b", {Line("one")}));
		TestTrue(TEXT("back"), cast.manager.GetView(again).portraitVisible);
	}
	return true;
}
