// Text presentation: expected tests 21-30 and 114.
#include "Core/DialogText.h"
#include "DialogTestsHelper.h"

using namespace DialogTest;

namespace
{
struct FScreen
{
	FTexts texts;
	FDialogManager manager;

	FScreen()
	{
		texts.entries = {{"text_one", "Hello, world!"}, {"text_two", "Bye."}};
		manager.SetTextSource(&texts);
	}

	std::string Shown(FDialogSessionId session) const
	{
		std::string all;
		for (const std::string& line : manager.GetView(session).lines)
		{
			all += (all.empty() ? "" : "|") + line;
		}
		return all;
	}

	FDialogSessionId Start()
	{
		return Run(manager, Dialog("a", {Line("one"), Line("two")}));
	}
};
}

DIALOG_TEST(TypewriterTest, "Text.T021_T023_CharacterByCharacter")
{
	FScreen screen;
	screen.manager.SetTextSpeed(10.0f);
	const FDialogSessionId session = screen.Start();
	TestEqual(TEXT("nothing yet"), screen.Shown(session), std::string());
	screen.manager.Tick(0.1f);
	TestEqual(TEXT("one"), screen.Shown(session), std::string("H"));
	screen.manager.Tick(0.45f);
	TestEqual(TEXT("five"), screen.Shown(session), std::string("Hello"));
	screen.manager.Tick(10.0f);
	TestEqual(TEXT("all"), screen.Shown(session), std::string("Hello, world!"));
	TestFalse(TEXT("done"), screen.manager.GetView(session).revealing);
	return true;
}

DIALOG_TEST(ImmediateTest, "Text.T022_WholeLineAtOnce")
{
	FScreen screen;
	const FDialogSessionId session = screen.Start();
	TestEqual(TEXT("all"), screen.Shown(session), std::string("Hello, world!"));
	return true;
}

DIALOG_TEST(SpeedChangeTest, "Text.T024_ChangeSpeedWhileShowing")
{
	FScreen screen;
	screen.manager.SetTextSpeed(10.0f);
	const FDialogSessionId session = screen.Start();
	screen.manager.Tick(0.2f);
	TestTrue(TEXT("set"), screen.manager.SetSessionTextSpeed(session, 100.0f));
	screen.manager.Tick(0.05f);
	TestEqual(TEXT("faster"), screen.Shown(session), std::string("Hello, "));
	screen.manager.SetSessionTextSpeed(session, 0.0f);
	TestEqual(TEXT("instant"), screen.Shown(session), std::string("Hello, world!"));
	TestFalse(TEXT("unknown session"), screen.manager.SetSessionTextSpeed(99, 1.0f));
	return true;
}

DIALOG_TEST(RevealTest, "Text.T025_T026_ConfirmRevealsFirst")
{
	FScreen screen;
	screen.manager.SetTextSpeed(10.0f);
	const FDialogSessionId session = screen.Start();
	TestFalse(TEXT("cannot skip ahead"), screen.manager.Next(session));
	TestTrue(TEXT("reveals"), screen.manager.Confirm(session));
	TestEqual(TEXT("all"), screen.Shown(session), std::string("Hello, world!"));
	TestEqual(TEXT("same line"), NodeId(screen.manager, session), std::string("one"));
	screen.manager.Confirm(session);
	TestEqual(TEXT("next line"), NodeId(screen.manager, session), std::string("two"));

	screen.manager.SetAdvanceWhileRevealing(true);
	TestTrue(TEXT("when configured"), screen.manager.Next(session));
	TestEqual(TEXT("finished"), screen.manager.GetState(session), EDialogState::Finished);
	return true;
}

DIALOG_TEST(PunctuationTest, "Text.T027_T028_PunctuationAndLines")
{
	FScreen screen;
	screen.texts.entries["text_one"] = "Wait... what?!\n\"No,\" she said; then - nothing.";
	const FDialogSessionId session = screen.Start();
	TestEqual(TEXT("kept"), screen.Shown(session),
	          std::string("Wait... what?!|\"No,\" she said; then - nothing."));
	return true;
}

DIALOG_TEST(AccentTest, "Text.T029_AccentedCharacters")
{
	FScreen screen;
	screen.texts.entries["text_one"] = "\xC3\x89t\xC3\xA9 \xC3\xA0 \xE2\x99\xA5"; // "Ete a <heart>" with accents
	screen.manager.SetTextSpeed(1.0f);
	const FDialogSessionId session = screen.Start();
	screen.manager.Tick(3.0f);
	TestEqual(TEXT("three characters, not bytes"), screen.Shown(session), std::string("\xC3\x89t\xC3\xA9"));
	TestEqual(TEXT("length"), DialogTextLength(screen.texts.entries["text_one"]), 7);
	return true;
}

DIALOG_TEST(OverflowTest, "Text.T030_TextBiggerThanTheWindow")
{
	FScreen screen;
	screen.texts.entries["text_one"] = "one two three four five";
	screen.manager.SetPageSize(9, 2);
	const FDialogSessionId session = screen.Start();
	TestEqual(TEXT("page 1"), screen.Shown(session), std::string("one two|three"));
	TestEqual(TEXT("pages"), screen.manager.GetView(session).pageCount, 2);
	TestTrue(TEXT("next page"), screen.manager.Next(session));
	TestEqual(TEXT("page 2"), screen.Shown(session), std::string("four five"));
	screen.manager.Next(session);
	TestEqual(TEXT("then the next line"), NodeId(screen.manager, session), std::string("two"));

	const std::vector<std::string> cut = WrapDialogText("abcdefgh ij", 3);
	TestEqual(TEXT("long words are cut"), cut.size(), size_t{4});
	TestEqual(TEXT("last piece"), cut[2], std::string("gh"));
	return true;
}

DIALOG_TEST(SettingsWhileShownTest, "Text.T024_SettingsWhileALineIsShown")
{
	FScreen screen;
	screen.manager.SetTextSpeed(10.0f);
	screen.texts.entries["text_one"] = "one two three four five";
	screen.manager.SetPageSize(9, 2);
	const FDialogSessionId session = screen.Start();
	screen.manager.SetTextSpeed(0.0f);
	TestFalse(TEXT("speed 0 finishes the reveal"), screen.manager.GetView(session).revealing);
	screen.manager.Next(session);
	screen.manager.SetPageSize(9, 2);
	screen.manager.SetLanguage("");
	TestEqual(TEXT("nothing changed, same page"), screen.manager.GetView(session).page, 1);

	const std::vector<std::string> lines = WrapDialogText("Hi\r\n\xC3\xA9t\xC3\xA9 ici", 3);
	TestEqual(TEXT("lines"), lines.size(), size_t{3});
	TestEqual(TEXT("no carriage return"), lines[0], std::string("Hi"));
	TestEqual(TEXT("cut by characters, not bytes"), lines[1], std::string("\xC3\xA9t\xC3\xA9"));
	return true;
}

DIALOG_TEST(LanguageTest, "Text.T114_MissingTextAndLanguages")
{
	FScreen screen;
	screen.texts.entries["fr:text_one"] = "Salut !";
	const FDialogSessionId session = screen.Start();
	screen.manager.SetLanguage("fr");
	TestEqual(TEXT("switched"), screen.Shown(session), std::string("Salut !"));
	screen.manager.Next(session);
	TestEqual(TEXT("placeholder"), screen.Shown(session), std::string("[text_two]"));
	TestTrue(TEXT("flagged"), screen.manager.GetView(session).missingText);
	TestTrue(TEXT("the dialogue goes on"), screen.manager.Next(session));
	return true;
}
