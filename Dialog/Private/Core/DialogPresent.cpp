// The UI side: telling the presenter what changed, and the window settings of a session.
#include "Core/DialogInternal.h"

// Everything a view depends on, cheap to compare: the presenter is only told about changes.
FDialogShown FDialogManager::FImpl::Signature(const FDialogSession& session) const
{
	FDialogShown shown;
	shown.visible = session.IsActive();
	shown.state = session.state;
	if (shown.visible)
	{
		shown.node = session.node;
		shown.page = session.page;
		shown.characters = static_cast<int32>(session.revealed);
		shown.selected = session.selected;
		shown.version = session.version;
	}
	return shown;
}

void FDialogManager::FImpl::Present()
{
	if (!presenter)
	{
		return;
	}
	for (auto& [id, session] : sessions)
	{
		const FDialogShown shown = Signature(session);
		if (shown == session.shown)
		{
			continue;
		}
		const bool wasVisible = session.shown.visible;
		session.shown = shown;
		try
		{
			if (shown.visible)
			{
				presenter->Present(id, View(session));
			}
			else if (wasVisible)
			{
				presenter->Hide(id);
			}
		}
		catch (...)
		{
			// Same rule as listeners: the UI cannot break a step.
		}
	}
}

FDialogWindow FDialogManager::FImpl::WindowOf(const FDialogSession& session) const
{
	FDialogWindow window = session.window;
	window.columns = window.columns > 0 ? window.columns : columns;
	window.rows = window.rows > 0 ? window.rows : rows;
	return window;
}

void FDialogManager::SetPresenter(IDialogPresenter* presenter)
{
	FImpl* impl = mImpl.get();
	impl->Do([impl, presenter] {
		if (impl->presenter != presenter)
		{
			impl->presenter = presenter;
			// The new one has been told nothing: Do() presents every open window.
			for (auto& [id, session] : impl->sessions)
			{
				session.shown = FDialogShown();
			}
		}
		return true;
	});
}

bool FDialogManager::SetWindow(FDialogSessionId session, const FDialogWindow& window)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, window] {
		FDialogSession* found = impl->Find(session);
		if (!found)
		{
			return false;
		}
		if (found->window == window)
		{
			return true;
		}
		const FDialogWindow before = impl->WindowOf(*found);
		found->window = window;
		const FDialogWindow after = impl->WindowOf(*found);
		++found->version;
		// Only a new size wraps again; moving or aligning keeps the page.
		if (found->IsActive() && (before.columns != after.columns || before.rows != after.rows))
		{
			impl->LoadText(*found);
			found->revealed = found->pageLength;
		}
		return true;
	});
}

bool FDialogManager::SetPortraitVisible(FDialogSessionId session, bool visible)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, visible] {
		FDialogSession* found = impl->Find(session);
		if (!found)
		{
			return false;
		}
		if (found->portraitHidden == visible)
		{
			found->portraitHidden = !visible;
			++found->version;
		}
		return true;
	});
}
