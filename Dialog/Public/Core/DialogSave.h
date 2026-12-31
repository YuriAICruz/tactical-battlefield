#pragma once
#include "Core/DialogDefinition.h"

// What a save game has to keep. Plain data: the game writes it in its own format.

struct FDialogSnapshot
{
	FName dialogId;
	FName actorId;
	FName nodeId;
	bool suspended = false;
	bool waiting = false; // for an action; restoring counts it as done
	int32 page = 0;
	int32 revealed = -1; // characters of the page shown, -1 = all
	int32 selected = 0;
	int32 choice = -1; // the choice whose actions were running
	uint32 nextAction = 0; // the first action still to run after a wait
	std::vector<std::string> done; // actions that already ran
	std::map<FName, FDialogValue> locals;
	std::vector<std::pair<FName, FName>> history; // (node, choice)
	bool inputEnabled = true;
	float textSpeed = -1.0f; // < 0: the manager's
};

// What all sessions share.
struct FDialogShared
{
	std::map<FName, FDialogValue> globals;
	std::map<FName, FName> chosen; // "dialogId/nodeId" -> choice id
};
