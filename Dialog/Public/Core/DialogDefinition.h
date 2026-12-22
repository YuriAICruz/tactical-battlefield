#pragma once
#include "Platform/DialogTypes.h"

// Dialogue definitions: plain data the client fills in (from Lua, a file...). Every id is a client id; the DLL never
// interprets it and never stores the text itself.

// A number or a string: variables, condition operands, action arguments and game state answers.
struct FDialogValue
{
	bool isText = false;
	int64 number = 0;
	std::string text;

	static FDialogValue Number(int64 value) { return {false, value, {}}; }
	static FDialogValue Text(std::string value) { return {true, 0, std::move(value)}; }

	bool operator==(const FDialogValue& other) const
	{
		return isText == other.isText && (isText ? text == other.text : number == other.number);
	}
};

enum class EDialogCompare : uint8
{
	Equal,
	NotEqual,
	Less,
	LessEqual,
	Greater,
	GreaterEqual
};

// `source` says where the value comes from. "local" and "global" are variables, "choice" is the history of chosen
// options (key "dialogId/nodeId"); any other source is asked to the client (inventory, quest, relationship, time...).
struct FDialogCondition
{
	FName source;
	FName key;
	EDialogCompare compare = EDialogCompare::Equal;
	FDialogValue value;
};

// "set_local", "add_local", "set_global" and "add_global" are handled by the DLL; any other type goes to the client.
struct FDialogAction
{
	FName type;
	FName key;
	FDialogValue value;
	bool everyVisit = false; // default: at most once per session
	bool wait = false; // the session waits until the client completes it (animations...)
};

struct FDialogChoice
{
	FName id;
	FName textId;
	FName next; // empty = end the conversation
	std::vector<FDialogCondition> conditions; // all must pass, else the choice is disabled
	bool hideWhenDisabled = false;
	std::vector<FDialogAction> actions;
};

// Taken (first match wins) after the node, instead of `next`.
struct FDialogBranch
{
	std::vector<FDialogCondition> conditions;
	FName next; // empty = end the conversation
};

enum class EDialogSlot : uint8
{
	Default, // the speaker's own slot
	Left,
	Center,
	Right,
	None // no portrait
};

struct FDialogNode
{
	FName id; // unique in the dialogue
	FName speakerId; // empty = no speaker (narration)
	FName textId;
	FName expression; // portrait expression, empty = the speaker's default
	EDialogSlot slot = EDialogSlot::Default;
	FName next; // empty = the following node in list order
	bool end = false; // the dialogue ends after this node (next is ignored)
	bool actionOnly = false; // no text: run actions and branches, then move on
	std::vector<FDialogChoice> choices;
	std::vector<FDialogBranch> branches;
	std::vector<FDialogAction> actions; // run in order when the node is entered
	float autoSeconds = -1.0f; // >= 0: move on by itself after the text is shown
	int32 defaultChoice = 0;
	FName fallback; // used when every choice is disabled
	std::map<FName, int32> params; // opaque, client-defined
};

// What happens to a line whose speaker is gone.
enum class EDialogUnavailable : uint8
{
	HidePortrait, // keep the name, go on
	Jump, // go to `unavailableNode` of the running dialogue
	Cancel
};

struct FDialogSpeaker
{
	FName id;
	FName nameId; // text id of the shown name, empty = the id itself
	std::map<FName, FName> portraits; // expression -> portrait id; the "" key is the default
	EDialogSlot slot = EDialogSlot::Left;
	EDialogUnavailable onUnavailable = EDialogUnavailable::HidePortrait;
	FName unavailableNode;
};

enum class EDialogCancelPolicy : uint8
{
	Ignore,
	Skip,
	Cancel
};

enum class EDialogAnchor : uint8
{
	Bottom,
	Middle,
	Top
};

enum class EDialogAlign : uint8
{
	Left,
	Center,
	Right
};

// How the window should look. The DLL uses `columns` and `rows` to wrap and page; the rest is for the UI.
struct FDialogWindow
{
	FName layout; // client id
	EDialogAnchor anchor = EDialogAnchor::Bottom;
	int32 x = 0; // offset from the anchor
	int32 y = 0;
	EDialogAlign align = EDialogAlign::Left;
	int32 columns = 0; // 0 = the manager's page size
	int32 rows = 0;

	bool operator==(const FDialogWindow&) const = default;
};

struct FDialogDefinition
{
	FDialogWindow window;
	FName id;
	std::vector<FDialogNode> nodes; // the first one is the start
	bool skippable = true;
	bool scripted = false; // plays by itself and ignores input
	bool lockMovement = false;
	std::vector<FName> pausedSystems;
	EDialogCancelPolicy cancelPolicy = EDialogCancelPolicy::Ignore;
};
