#pragma once
#include "Core/DialogDefinition.h"

// What a UI draws, as a copy. The DLL does no drawing.

struct FDialogChoiceView
{
	int32 index = 0; // what Choose takes
	FName id;
	std::vector<std::string> lines;
	bool enabled = true;
	bool selected = false;
};

struct FDialogView
{
	bool windowVisible = false; // false for unknown, not started, finished or cancelled sessions
	FName nodeId;
	FName speakerId;
	std::string speakerName; // empty for narration
	bool portraitVisible = false;
	FName portraitId;
	FName expression;
	EDialogSlot slot = EDialogSlot::None;
	std::vector<std::string> lines; // the current page, only the characters revealed so far
	int32 page = 0;
	int32 pageCount = 0;
	bool revealing = false; // characters of the page are still to come
	bool missingText = false; // the text id had no text
	std::vector<FDialogChoiceView> choices; // empty until the text is read
	FDialogWindow window; // with the page size in use
	bool moreIndicator = false; // shown in full, and there is more to read
	bool choiceIndicator = false; // the player has to pick
};
