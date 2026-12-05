#pragma once
#include "Platform/CoreTypes.h"

// Conversation mode: a dialogue between characters. Each line has a speaker, optional choices for the player,
// and optional jumps, so the dialogue is a small graph. The DLL only runs the graph (current line, choices,
// jumps, finish) and records the attributes set by chosen choices. It never stores or renders text:
// speakerId and textId are client data ids (Lua table, localisation file...).

enum class EConversationState : uint8
{
	NotStarted,
	Showing,
	Finished
};

struct BATTLEFIELD_API FConversationChoice
{
	FName textId; // client data id, never interpreted
	FName next; // line id; empty = end the conversation
	FName attribute; // optional: recorded in the result when chosen
	int32 value = 0;
};

struct BATTLEFIELD_API FConversationLine
{
	FName id; // unique in the conversation
	FName speakerId; // client data id (character)
	FName textId; // client data id (what is said)
	FName next; // optional, only used by lines without choices; empty = following line in list order
	std::vector<FConversationChoice> choices;
	std::map<FName, int32> params; // opaque, client-defined (mood, portrait...)
};

class BATTLEFIELD_API FConversation
{
public:
	// All callbacks fire after the state is updated, so they may read GetCurrentLine()/GetState()/GetResult().
	// The line reference is valid only during the call.
	std::function<void(const FConversationLine&)> OnLineShown;
	std::function<void(const FConversationLine&, int32 choiceIndex)> OnChoiceMade; // before OnLineShown/OnFinished of the target
	std::function<void()> OnFinished; // after the last line, an ending choice, or Skip

	bool AddLine(const FConversationLine& line); // false: empty or duplicate id, or already started
	bool Start(); // validates every `next` target, shows the first line; false if empty, started or graph invalid
	bool Advance(); // only for a line without choices; false (no change) otherwise
	bool Choose(int32 index); // only for a line with choices and an index in range; false (no change) otherwise
	bool Skip(); // finishes now, records nothing; false unless Showing
	void Reset(); // back to NotStarted, lines are kept, result and queue are cleared

	const FConversationLine* GetCurrentLine() const; // nullptr unless Showing
	EConversationState GetState() const;
	int32 GetLineCount() const;
	// Attributes recorded by chosen choices (attribute -> value); a later choice overwrites the same key.
	const std::map<FName, int32>& GetResult() const;

private:
	struct FStep
	{
		enum class EKind : uint8 { Advance, Choose, Skip };
		EKind kind = EKind::Advance;
		int32 index = -1;
	};

	bool Run(const FStep& step);
	bool CanApply(const FStep& step) const;
	void Apply(const FStep& step);
	void Finish();
	void ShowCurrent();
	void DrainQueue();

	std::vector<FConversationLine> mLines;
	std::map<FName, int32> mIndexById;
	std::map<FName, int32> mResult;
	EConversationState mState = EConversationState::NotStarted;
	int32 mCurrent = -1;
	bool mDispatching = false; // true while a callback may be running
	std::vector<FStep> mQueue; // calls made from inside a callback
};
