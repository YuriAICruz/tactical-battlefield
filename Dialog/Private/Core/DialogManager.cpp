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
	FImpl* impl = mImpl.get();
	impl->Do([impl, charactersPerSecond] {
		impl->textSpeed = std::max(0.0f, charactersPerSecond);
		// A line being revealed at the old speed would never finish at speed 0.
		for (auto& [id, session] : impl->sessions)
		{
			if (session.IsActive() && impl->SpeedOf(session) <= 0.0f)
			{
				session.revealed = session.pageLength;
			}
		}
		return true;
	});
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
	FImpl* impl = mImpl.get();
	impl->Do([impl] {
		++impl->textStamp;
		for (auto& [id, session] : impl->sessions)
		{
			if (session.IsActive())
			{
				impl->LoadText(session);
				session.revealed = session.pageLength;
			}
		}
		return true;
	});
}

FDialogSessionId FDialogManager::Create(const FName& dialogId, const FName& actorId)
{
	const auto found = mImpl->dialogs.find(dialogId);
	if (found == mImpl->dialogs.end())
	{
		return 0;
	}
	const FDialogSessionId id = ++mImpl->lastSession;
	FDialogSession& session = mImpl->sessions[id];
	session.id = id;
	session.actor = actorId;
	session.graph = found->second;
	session.window = found->second->definition.window;
	return id;
}

bool FDialogManager::Start(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		if (!found || found->state != EDialogState::Created || impl->ActorBusy(found->actor, session))
		{
			return false;
		}
		found->starting = false;
		found->state = EDialogState::Waiting; // no second start from a listener
		impl->Lock(*found);
		impl->Emit(EDialogEvent::Started, *found);
		impl->Enter(*found, 0);
		return true;
	});
}

bool FDialogManager::Next(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		return found && impl->Advance(*found);
	});
}

bool FDialogManager::Confirm(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		return found && impl->Confirm(*found);
	});
}

bool FDialogManager::Choose(FDialogSessionId session, int32 index)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, index] {
		FDialogSession* found = impl->Find(session);
		return found && impl->Choose(*found, index);
	});
}

void FDialogManager::SetState(const IDialogState* state) { mImpl->state = state; }

bool FDialogManager::Remove(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		if (!found)
		{
			return false;
		}
		impl->Unlock(*found);
		const bool visible = found->shown.visible;
		impl->sessions.erase(session);
		if (visible && impl->presenter)
		{
			impl->presenter->Hide(session);
		}
		return true;
	});
}

bool FDialogManager::Cancel(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		if (!found || (!found->IsRunning() && found->state != EDialogState::Suspended))
		{
			return false;
		}
		impl->Cancel(*found);
		return true;
	});
}

void FDialogManager::Tick(float seconds)
{
	if (seconds <= 0.0f)
	{
		return;
	}
	FImpl* impl = mImpl.get();
	impl->Do([impl, seconds] {
		for (auto& [id, session] : impl->sessions)
		{
			if (!session.IsActive())
			{
				continue;
			}
			if (impl->IsRevealing(session))
			{
				session.revealed = std::min<double>(session.pageLength,
				                                    session.revealed + seconds * impl->SpeedOf(session));
				impl->RepeatHeld(session, seconds);
				continue; // the auto delay starts once the text is up
			}
			impl->RepeatHeld(session, seconds);
			impl->AutoAdvance(session, seconds);
		}
		return true;
	});
}

bool FDialogManager::SetSessionTextSpeed(FDialogSessionId session, float charactersPerSecond)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, charactersPerSecond] {
		FDialogSession* found = impl->Find(session);
		if (!found)
		{
			return false;
		}
		found->textSpeed = charactersPerSecond;
		if (found->IsActive() && impl->SpeedOf(*found) <= 0.0f)
		{
			found->revealed = found->pageLength;
		}
		return true;
	});
}

void FDialogManager::NotifyAvailable(const FName& speakerId)
{
	mImpl->gone.erase(speakerId);
}

void FDialogManager::NotifyUnavailable(const FName& speakerId)
{
	FImpl* impl = mImpl.get();
	impl->Do([impl, speakerId] {
		impl->gone.insert(speakerId);
		for (auto& [id, session] : impl->sessions)
		{
			if (session.IsActive() && session.Node().speakerId == speakerId)
			{
				const int32 jump = impl->SpeakerLeft(session);
				if (jump >= 0)
				{
					impl->Emit(EDialogEvent::LineFinished, session);
					impl->Enter(session, jump);
				}
			}
		}
		return true;
	});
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
