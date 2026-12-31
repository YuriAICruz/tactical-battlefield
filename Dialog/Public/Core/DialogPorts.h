#pragma once
#include "Core/DialogView.h"

// What the client plugs into the manager. The manager does not own these objects; they must outlive it.

// Text in the player's language. Return false when `textId` has no text: the manager shows "[textId]" instead.
class IDialogText
{
public:
	virtual ~IDialogText() = default;
	virtual bool Resolve(const FName& textId, const FName& language, std::string& out) const = 0;
};

// The game's state: inventory, quests, relationships, time... `source` and `key` are the client's own names.
// Return false when unknown: a condition on it then fails.
class IDialogState
{
public:
	virtual ~IDialogState() = default;
	virtual bool Query(const FName& source, const FName& key, FDialogValue& out) const = 0;
};

// The game's side of actions: quests, inventory, animations... When `token` is not 0 the session waits until
// FDialogManager::Complete(token) is called (from here or later).
class IDialogActions
{
public:
	virtual ~IDialogActions() = default;
	virtual void Execute(uint32 session, const FDialogAction& action, uint64 token) = 0;
};

// The UI. Told when what a session shows changes, and when its window has to close.
class IDialogPresenter
{
public:
	virtual ~IDialogPresenter() = default;
	virtual void Present(uint32 session, const FDialogView& view) = 0;
	virtual void Hide(uint32 session) = 0;
};

// The game's locks: "movement" or a system to pause. Each Acquire returns its own token, so releasing it leaves
// locks held by others in place.
class IDialogLocks
{
public:
	virtual ~IDialogLocks() = default;
	virtual uint64 Acquire(uint32 session, const FName& reason) = 0;
	virtual void Release(uint64 token) = 0;
};

// Who is still there (actors, speakers).
class IDialogWorld
{
public:
	virtual ~IDialogWorld() = default;
	virtual bool IsAvailable(const FName& id) const = 0;
};
