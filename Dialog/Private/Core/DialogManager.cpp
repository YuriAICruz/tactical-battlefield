// The public calls of FDialogManager.
#include "Core/DialogInternal.h"

#include <algorithm>

FDialogManager::FDialogManager() : mImpl(std::make_unique<FImpl>()) {}
FDialogManager::~FDialogManager() = default;

FDialogReport FDialogManager::Register(const FDialogDefinition& definition)
{
	std::vector<FName> known;
	for (const auto& [id, speaker] : mImpl->speakers)
	{
		known.push_back(id);
	}
	FDialogReport report = ValidateDialog(definition, known.empty() ? nullptr : &known);
	if (!report.IsValid())
	{
		return report;
	}
	auto graph = std::make_shared<FDialogGraph>();
	graph->definition = definition;
	for (size_t i = 0; i < definition.nodes.size(); ++i)
	{
		graph->ids[definition.nodes[i].id] = static_cast<int32>(i);
	}
	mImpl->dialogs[definition.id] = std::move(graph);
	return report;
}

bool FDialogManager::RegisterSpeaker(const FDialogSpeaker& speaker)
{
	if (speaker.id.empty())
	{
		return false;
	}
	mImpl->speakers[speaker.id] = speaker;
	return true;
}

bool FDialogManager::HasDialog(const FName& dialogId) const
{
	return mImpl->dialogs.count(dialogId) > 0;
}

void FDialogManager::SetTextSource(const IDialogText* text) { mImpl->text = text; }
void FDialogManager::SetWorld(const IDialogWorld* world) { mImpl->world = world; }
void FDialogManager::SetAdvanceWhileRevealing(bool allowed) { mImpl->advanceWhileRevealing = allowed; }

void FDialogManager::SetTextSpeed(float charactersPerSecond)
{
	mImpl->textSpeed = std::max(0.0f, charactersPerSecond);
	// A line being revealed at the old speed would never finish at speed 0.
	for (auto& [id, session] : mImpl->sessions)
	{
		if (session.IsActive() && mImpl->SpeedOf(session) <= 0.0f)
		{
			session.revealed = session.pageLength;
		}
	}
}

void FDialogManager::SetLanguage(const FName& language)
{
	if (mImpl->language == language)
	{
		return;
	}
	mImpl->language = language;
	Rewrap();
}

void FDialogManager::SetPageSize(int32 columns, int32 rows)
{
	if (mImpl->columns == columns && mImpl->rows == rows)
	{
		return;
	}
	mImpl->columns = columns;
	mImpl->rows = rows;
	Rewrap();
}

// Lines on screen follow a new language or window size. They go back to their first page, fully shown.
void FDialogManager::Rewrap()
{
	for (auto& [id, session] : mImpl->sessions)
	{
		if (session.IsActive())
		{
			mImpl->LoadText(session);
			session.revealed = session.pageLength;
		}
	}
}

FDialogSessionId FDialogManager::Create(const FName& dialogId)
{
	const auto found = mImpl->dialogs.find(dialogId);
	if (found == mImpl->dialogs.end())
	{
		return 0;
	}
	const FDialogSessionId id = ++mImpl->lastSession;
	mImpl->sessions[id].graph = found->second;
	return id;
}

bool FDialogManager::Start(FDialogSessionId session)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found || found->state != EDialogState::Created)
	{
		return false;
	}
	mImpl->Enter(*found, 0);
	return true;
}

bool FDialogManager::Next(FDialogSessionId session)
{
	FDialogSession* found = mImpl->Find(session);
	return found && mImpl->Advance(*found);
}

bool FDialogManager::Confirm(FDialogSessionId session)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found || !found->IsActive())
	{
		return false;
	}
	if (mImpl->IsRevealing(*found))
	{
		found->revealed = found->pageLength;
		return true;
	}
	return mImpl->Advance(*found);
}

bool FDialogManager::Choose(FDialogSessionId session, int32 index)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found || found->state != EDialogState::Choosing || !mImpl->IsRead(*found))
	{
		return false;
	}
	const std::vector<FDialogChoice>& choices = found->Node().choices;
	if (index < 0 || index >= static_cast<int32>(choices.size()))
	{
		return false;
	}
	const FName& next = choices[static_cast<size_t>(index)].next;
	mImpl->Enter(*found, next.empty() ? -1 : found->graph->ids.at(next));
	return true;
}

bool FDialogManager::Remove(FDialogSessionId session)
{
	return mImpl->sessions.erase(session) > 0;
}

void FDialogManager::Tick(float seconds)
{
	if (seconds <= 0.0f)
	{
		return;
	}
	for (auto& [id, session] : mImpl->sessions)
	{
		if (session.IsActive() && mImpl->IsRevealing(session))
		{
			session.revealed = std::min<double>(session.pageLength,
			                                    session.revealed + seconds * mImpl->SpeedOf(session));
		}
	}
}

bool FDialogManager::SetSessionTextSpeed(FDialogSessionId session, float charactersPerSecond)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found)
	{
		return false;
	}
	found->textSpeed = charactersPerSecond;
	if (found->IsActive() && mImpl->SpeedOf(*found) <= 0.0f)
	{
		found->revealed = found->pageLength;
	}
	return true;
}

void FDialogManager::NotifyAvailable(const FName& speakerId)
{
	mImpl->gone.erase(speakerId);
}

void FDialogManager::NotifyUnavailable(const FName& speakerId)
{
	mImpl->gone.insert(speakerId);
	for (auto& [id, session] : mImpl->sessions)
	{
		if (session.IsActive() && session.Node().speakerId == speakerId)
		{
			mImpl->SpeakerLeft(session, 0);
		}
	}
}

EDialogState FDialogManager::GetState(FDialogSessionId session) const
{
	const FDialogSession* found = mImpl->Find(session);
	return found ? found->state : EDialogState::None;
}

const FDialogNode* FDialogManager::GetNode(FDialogSessionId session) const
{
	const FDialogSession* found = mImpl->Find(session);
	return found && found->IsActive() ? &found->Node() : nullptr;
}

FDialogView FDialogManager::GetView(FDialogSessionId session) const
{
	const FDialogSession* found = mImpl->Find(session);
	return found ? mImpl->View(*found) : FDialogView();
}
