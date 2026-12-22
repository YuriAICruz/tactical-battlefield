#pragma once
#include "Core/DialogManager.h"

#include <set>

// The state behind FDialogManager. Its member functions are spread over the .cpp files by topic.

struct FDialogGraph
{
	FDialogDefinition definition;
	std::map<FName, int32> ids;
};

struct FDialogSession
{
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

	bool IsActive() const { return state == EDialogState::Showing || state == EDialogState::Choosing; }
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

	FDialogSession* Find(FDialogSessionId id);

	// Flow. `target` is a node index, or -1 to end the dialogue.
	void Enter(FDialogSession& session, int32 target, int32 jumps = 0);
	int32 Following(const FDialogSession& session) const;
	bool Advance(FDialogSession& session);
	void Cancel(FDialogSession& session);
	void SpeakerLeft(FDialogSession& session, int32 jumps);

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
