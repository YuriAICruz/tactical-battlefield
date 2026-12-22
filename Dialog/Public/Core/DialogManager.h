#pragma once
#include "Core/DialogDefinition.h"
#include "Core/DialogEvents.h"
#include "Core/DialogPorts.h"
#include "Core/DialogSave.h"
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
	Waiting, // an action has to be completed first
	Finished,
	Cancelled,
	Suspended // put aside, can be resumed
};

// What the player asks for. The client maps its keys and buttons to these.
enum class EDialogCommand : uint8
{
	Confirm,
	Cancel,
	Up,
	Down
};

// Calls made from inside a listener or a port are queued: they run, in order, when the current call ends, and return
// true at once.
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

	// 0 when the dialogue is unknown. `actorId` is who is talking to it, for exclusive sessions.
	FDialogSessionId Create(const FName& dialogId, const FName& actorId = FName());
	bool Start(FDialogSessionId session); // only from Created

	// Lifecycle.
	void SetLocks(IDialogLocks* locks); // set before starting; the destructor releases nothing
	void SetExclusive(bool exclusive); // one running session per actor (default off)
	bool BindInteraction(const FName& targetId, const FName& dialogId); // an NPC or object; empty dialogId unbinds
	FDialogSessionId Interact(const FName& targetId, const FName& actorId = FName()); // creates and starts, or 0
	bool Skip(FDialogSessionId session); // to the next choice, waiting action or the end
	bool Suspend(FDialogSessionId session); // hides it and releases its locks
	bool Resume(FDialogSessionId session);
	void SetAutoDelay(float seconds); // for scripted lines without autoSeconds (default 2)

	// Save games. Register the dialogues before restoring.
	void SetSavingEnabled(bool enabled); // default true
	bool Save(FDialogSessionId session, FDialogSnapshot& out) const; // false: disabled or nothing to save
	FDialogSessionId Restore(const FDialogSnapshot& snapshot); // 0: unknown dialogue or node, or a busy actor
	FDialogShared SaveShared() const; // globals and remembered choices
	void RestoreShared(const FDialogShared& shared);
	bool Next(FDialogSessionId session); // next page or next line
	bool Confirm(FDialogSessionId session); // shows the rest of the text, else like Next
	bool Choose(FDialogSessionId session, int32 index); // once the text is read, an enabled choice

	// Input. A command that stays down is handled once, until released (or repeated by Tick).
	bool Press(FDialogSessionId session, EDialogCommand command);
	bool Release(FDialogSessionId session, EDialogCommand command);
	bool Bind(const FName& action, EDialogCommand command); // the client's action names
	void Unbind(const FName& action);
	bool PressAction(FDialogSessionId session, const FName& action); // false: not bound
	bool ReleaseAction(FDialogSessionId session, const FName& action);
	bool SetInputEnabled(FDialogSessionId session, bool enabled);
	void SetRepeat(float delaySeconds, float intervalSeconds); // 0 = no repeat (default)

	// Game state and variables.
	void SetState(const IDialogState* state);
	bool SetGlobal(const FName& name, const FDialogValue& value);
	bool SetLocal(FDialogSessionId session, const FName& name, const FDialogValue& value);
	FDialogValue GetGlobal(const FName& name) const; // 0 when never set
	FDialogValue GetLocal(FDialogSessionId session, const FName& name) const;
	bool Remove(FDialogSessionId session);
	bool Cancel(FDialogSessionId session); // ends an active or waiting session
	bool Complete(uint64 token); // the action a session waits for is done

	uint32 Subscribe(FDialogListener listener); // returns a handle for Unsubscribe
	bool Unsubscribe(uint32 handle);
	void SetActions(IDialogActions* actions);
	void SetPresenter(IDialogPresenter* presenter); // told after each call that changes a view
	bool SetWindow(FDialogSessionId session, const FDialogWindow& window);
	bool SetPortraitVisible(FDialogSessionId session, bool visible);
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
