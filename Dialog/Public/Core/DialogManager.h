#pragma once
#include "Core/DialogDefinition.h"
#include "Core/DialogPorts.h"
#include "Core/DialogValidator.h"
#include "Core/DialogView.h"

// Runs dialogues as sessions. Several sessions can exist at once; each owns its position and history.

using FDialogSessionId = uint32; // 0 = no session

enum class EDialogState : uint8
{
	None, // unknown session
	Created,
	Showing, // a line waits to be advanced
	Choosing, // a line waits for a choice
	Finished,
	Cancelled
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
	bool RegisterSpeaker(const FDialogSpeaker& speaker); // false: empty id
	bool HasDialog(const FName& dialogId) const;

	void SetTextSource(const IDialogText* text); // without one, the text id is shown
	void SetWorld(const IDialogWorld* world);
	void SetLanguage(const FName& language);
	void SetTextSpeed(float charactersPerSecond); // 0 = whole lines at once (default)
	void SetPageSize(int32 columns, int32 rows); // 0 = no limit
	void SetAdvanceWhileRevealing(bool allowed); // default false

	FDialogSessionId Create(const FName& dialogId); // 0 when the dialogue is unknown
	bool Start(FDialogSessionId session); // only from Created
	bool Next(FDialogSessionId session); // next page or next line
	bool Confirm(FDialogSessionId session); // shows the rest of the text, else like Next
	bool Choose(FDialogSessionId session, int32 index); // only once the text is read
	bool Remove(FDialogSessionId session);
	void Tick(float seconds); // reveals text
	bool SetSessionTextSpeed(FDialogSessionId session, float charactersPerSecond); // < 0 = the manager's
	void NotifyUnavailable(const FName& speakerId); // remembered until NotifyAvailable
	void NotifyAvailable(const FName& speakerId);

	EDialogState GetState(FDialogSessionId session) const;
	// Null unless Showing or Choosing. The pointer is valid until the session is removed.
	const FDialogNode* GetNode(FDialogSessionId session) const;
	FDialogView GetView(FDialogSessionId session) const;

private:
	void Rewrap();

	struct FImpl;
	std::unique_ptr<FImpl> mImpl;
};
