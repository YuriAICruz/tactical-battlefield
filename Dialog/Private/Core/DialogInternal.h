#pragma once
#include "Core/DialogManager.h"

#include <deque>
#include <set>

// The state behind FDialogManager. Its member functions are spread over the .cpp files by topic.

struct FDialogGraph
{
	FDialogDefinition definition;
	std::map<FName, int32> ids;
};

// What the presenter was last told about a session.
struct FDialogShown
{
	bool visible = false;
	EDialogState state = EDialogState::None;
	int32 node = -1;
	int32 page = 0;
	int32 characters = 0;
	int32 selected = 0;
	uint32 version = 0;

	bool operator==(const FDialogShown&) const = default;
};

struct FDialogSession
{
	FDialogWindow window;
	bool portraitHidden = false;
	uint32 version = 0; // bumped by changes the signature does not otherwise see
	FDialogShown shown;

	FDialogSessionId id = 0;
	std::shared_ptr<const FDialogGraph> graph;
	EDialogState state = EDialogState::Created;
	int32 node = -1;

	// The current line.
	std::vector<std::string> lines; // wrapped text
	int32 page = 0;
	double revealed = 0.0; // characters of the page shown so far
	int32 pageLength = 0; // characters of the page, kept by StartPage so that Tick does not count them again
	bool missingText = false;
	bool speakerGone = false;
	float textSpeed = -1.0f; // < 0: the manager's

	std::vector<bool> enabled; // per choice of the node, decided when the node is entered
	int32 selected = 0;
	std::vector<std::vector<std::string>> choiceLines; // wrapped labels, filled with the line's text

	std::set<std::string> done; // actions that already ran
	uint64 token = 0; // while Waiting
	size_t resume = 0; // the action to go on with
	int32 choice = -1; // the choice whose actions are running, -1 = the node's

	std::map<FName, FDialogValue> locals;
	std::vector<std::pair<FName, FName>> history; // (node, choice) in the order they were chosen
	std::map<EDialogCommand, float> held; // command -> seconds until it repeats
	bool inputEnabled = true;

	FName actor; // who is talking, for exclusive sessions
	std::vector<uint64> locks; // tokens of IDialogLocks
	IDialogLocks* lockOwner = nullptr; // who issued them
	bool starting = false; // Interact asked to start it, the call is still queued
	double waited = 0.0; // seconds the page has been fully shown, for auto advance
	EDialogState suspendedFrom = EDialogState::None;
	bool completed = false; // the awaited action ended while suspended
	uint32 textStamp = 0; // FImpl::textStamp when the line was loaded

	bool IsActive() const { return state == EDialogState::Showing || state == EDialogState::Choosing; }
	bool IsRunning() const { return IsActive() || state == EDialogState::Waiting; }
	const FDialogNode& Node() const { return graph->definition.nodes[static_cast<size_t>(node)]; }
};

struct FDialogManager::FImpl
{
	std::map<FName, std::shared_ptr<const FDialogGraph>> dialogs;
	std::map<FName, FDialogSpeaker> speakers;
	std::map<FDialogSessionId, FDialogSession> sessions;
	FDialogSessionId lastSession = 0;
	std::set<FName> gone; // speakers reported by NotifyUnavailable

	const IDialogText* text = nullptr;
	const IDialogWorld* world = nullptr;
	FName language;
	float textSpeed = 0.0f; // characters per second, 0 = at once
	bool advanceWhileRevealing = false;
	int32 columns = 0;
	int32 rows = 0;

	const IDialogState* state = nullptr;
	std::map<FName, FDialogValue> globals;
	std::map<FName, FName> chosen; // "dialogId/nodeId" -> choice id, the latest one of any session
	std::map<FName, EDialogCommand> bindings;
	float repeatDelay = 0.0f;
	float repeatInterval = 0.0f;

	IDialogActions* actions = nullptr;
	uint64 lastToken = 0;
	std::map<uint32, FDialogListener> listeners;
	uint32 lastListener = 0;
	std::deque<std::function<bool()>> queue; // calls made from a callback
	bool busy = false;
	IDialogPresenter* presenter = nullptr;
	IDialogLocks* locks = nullptr;
	bool exclusive = false;
	float autoDelay = 2.0f; // for scripted lines without their own delay
	std::map<FName, FName> interactions; // target -> dialogue
	uint32 textStamp = 0; // bumped when lines have to be wrapped again
	bool saving = true;

	void Lock(FDialogSession& session);
	void Unlock(FDialogSession& session);
	bool ActorBusy(const FName& actorId, FDialogSessionId except) const;
	void Proceed(FDialogSession& session);
	bool Skip(FDialogSession& session);
	void AutoAdvance(FDialogSession& session, float seconds);
	void CheckSpeaker(FDialogSession& session); // handles a speaker who is gone
	void RescueChoices(FDialogSession& session); // handles a question with nothing to pick

	FDialogShown Signature(const FDialogSession& session) const;
	void Present();
	FDialogWindow WindowOf(const FDialogSession& session) const;

	FDialogSession* Find(FDialogSessionId id);

	bool Do(std::function<bool()> call);
	void Emit(EDialogEvent type, const FDialogSession& session, const FName& choiceId = FName(),
	          const std::string& message = std::string());

	// Input.
	void ForgetHeld();
	bool Confirm(FDialogSession& session);
	bool Handle(FDialogSession& session, EDialogCommand command);
	bool CancelByPlayer(FDialogSession& session);
	bool MoveCursor(FDialogSession& session, int32 step);
	bool Choose(FDialogSession& session, int32 index);
	void RepeatHeld(FDialogSession& session, float seconds);

	// Conditions.
	bool Passes(const FDialogSession& session, const FDialogCondition& condition) const;
	bool PassesAll(const FDialogSession& session, const std::vector<FDialogCondition>& conditions) const;

	// Flow. `target` is a node index, or -1 to end the dialogue.
	// `from`: the first node action to run, when a wait ended.
	void Enter(FDialogSession& session, int32 target, size_t from = 0);
	void FinishChoice(FDialogSession& session, size_t from);
	int32 Following(const FDialogSession& session) const;
	bool Advance(FDialogSession& session);
	void Cancel(FDialogSession& session);
	void Fail(FDialogSession& session, const std::string& message); // Error, then Cancel
	int32 SpeakerLeft(FDialogSession& session);
	bool EnterChoices(FDialogSession& session);

	// Variables, placeholders and history.
	bool RunActions(FDialogSession& session, const std::vector<FDialogAction>& list, const std::string& owner,
	                size_t from);
	std::string Fill(const FDialogSession& session, const std::string& raw) const;
	bool Lookup(const FDialogSession& session, const FName& source, const FName& key, FDialogValue& out) const;

	// The current line.
	std::string Resolve(const FName& textId, bool* missing) const;
	void LoadText(FDialogSession& session);
	int32 PageCount(const FDialogSession& session) const;
	std::vector<std::string> PageLines(const FDialogSession& session) const;
	bool IsRevealing(const FDialogSession& session) const;
	bool IsRead(const FDialogSession& session) const; // last page, fully shown
	void StartPage(FDialogSession& session) const;
	float SpeedOf(const FDialogSession& session) const;
	FDialogView View(const FDialogSession& session) const;
};
