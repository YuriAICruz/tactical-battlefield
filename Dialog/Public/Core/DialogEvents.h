#pragma once
#include "Platform/DialogTypes.h"

// What happened in a session, for the rest of the game.

enum class EDialogEvent : uint8
{
	Started,
	LineShown, // a line with text appears
	LineFinished, // the player leaves it
	ChoiceMade,
	Finished,
	Cancelled,
	Error // missing text, no choice can be picked...
};

struct FDialogEvent
{
	EDialogEvent type = EDialogEvent::Started;
	uint32 session = 0;
	FName dialogId;
	FName nodeId; // empty for Finished and Cancelled
	FName choiceId; // ChoiceMade
	std::string message; // Error
};

using FDialogListener = std::function<void(const FDialogEvent&)>;
