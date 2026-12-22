#pragma once
#include "Core/DialogDefinition.h"
#include "Core/DialogValidator.h"

// Runs dialogues as sessions. Several sessions can exist at once; each owns its position and history.

using FDialogSessionId = uint32; // 0 = no session

enum class EDialogState : uint8
{
	None, // unknown session
	Created,
	Showing, // a line waits to be advanced
	Choosing, // a line waits for a choice
	Finished
};

class DIALOG_API FDialogManager
{
public:
	FDialogManager();
	~FDialogManager();
	FDialogManager(const FDialogManager&) = delete;
	FDialogManager& operator=(const FDialogManager&) = delete;

	// Adds or replaces a dialogue. On errors nothing changes. Running sessions keep the definition they started with.
	FDialogReport Register(const FDialogDefinition& definition);
	bool HasDialog(const FName& dialogId) const;

	FDialogSessionId Create(const FName& dialogId); // 0 when the dialogue is unknown
	bool Start(FDialogSessionId session); // only from Created
	bool Next(FDialogSessionId session); // only while Showing
	bool Choose(FDialogSessionId session, int32 index); // only while Choosing, index in range
	bool Remove(FDialogSessionId session);

	EDialogState GetState(FDialogSessionId session) const;
	// Null unless Showing or Choosing. The pointer is valid until the session is removed.
	const FDialogNode* GetNode(FDialogSessionId session) const;

private:
	struct FImpl;
	std::unique_ptr<FImpl> mImpl;
};
