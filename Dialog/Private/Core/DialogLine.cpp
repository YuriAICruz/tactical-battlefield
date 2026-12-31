// The current line: text, pages, reveal and what the UI sees.
#include "Core/DialogInternal.h"
#include "Core/DialogText.h"

#include <algorithm>

std::string FDialogManager::FImpl::Resolve(const FName& textId, bool* missing) const
{
	std::string out;
	if (textId.empty())
	{
		return out;
	}
	if (!text)
	{
		return textId;
	}
	if (!text->Resolve(textId, language, out))
	{
		if (missing)
		{
			*missing = true;
		}
		return "[" + textId + "]";
	}
	return out;
}

void FDialogManager::FImpl::LoadText(FDialogSession& session)
{
	session.missingText = false;
	const int32 width = WindowOf(session).columns;
	session.textStamp = textStamp;
	session.lines = WrapDialogText(Fill(session, Resolve(session.Node().textId, &session.missingText)), width);
	session.choiceLines.clear();
	for (const FDialogChoice& choice : session.Node().choices)
	{
		session.choiceLines.push_back(WrapDialogText(Fill(session, Resolve(choice.textId, nullptr)), width));
	}
	session.page = 0;
	++session.version;
	StartPage(session);
}

int32 FDialogManager::FImpl::PageCount(const FDialogSession& session) const
{
	const int32 count = static_cast<int32>(session.lines.size());
	const int32 height = WindowOf(session).rows;
	return height <= 0 ? 1 : std::max(1, (count + height - 1) / height);
}

std::vector<std::string> FDialogManager::FImpl::PageLines(const FDialogSession& session) const
{
	const size_t count = session.lines.size();
	const int32 height = WindowOf(session).rows;
	const size_t first =
		height <= 0 ? 0 : std::min(count, static_cast<size_t>(session.page) * static_cast<size_t>(height));
	const size_t last = height <= 0 ? count : std::min(count, first + static_cast<size_t>(height));
	return {session.lines.begin() + static_cast<std::ptrdiff_t>(first),
	        session.lines.begin() + static_cast<std::ptrdiff_t>(last)};
}

float FDialogManager::FImpl::SpeedOf(const FDialogSession& session) const
{
	return session.textSpeed < 0.0f ? textSpeed : session.textSpeed;
}

void FDialogManager::FImpl::StartPage(FDialogSession& session) const
{
	session.pageLength = 0;
	for (const std::string& line : PageLines(session))
	{
		session.pageLength += DialogTextLength(line);
	}
	session.revealed = SpeedOf(session) <= 0.0f ? session.pageLength : 0.0;
	session.waited = 0.0;
}

bool FDialogManager::FImpl::IsRevealing(const FDialogSession& session) const
{
	return session.revealed < session.pageLength;
}

bool FDialogManager::FImpl::IsRead(const FDialogSession& session) const
{
	return !IsRevealing(session) && session.page + 1 >= PageCount(session);
}

FDialogView FDialogManager::FImpl::View(const FDialogSession& session) const
{
	FDialogView view;
	if (!session.IsActive())
	{
		return view;
	}
	const FDialogNode& node = session.Node();
	view.windowVisible = true;
	view.nodeId = node.id;
	view.speakerId = node.speakerId;
	view.expression = node.expression;
	view.page = session.page;
	view.pageCount = PageCount(session);
	view.revealing = IsRevealing(session);
	view.missingText = session.missingText;
	view.window = WindowOf(session);
	view.choiceIndicator = session.state == EDialogState::Choosing && IsRead(session);
	view.moreIndicator = !view.revealing && (session.page + 1 < view.pageCount ||
	                                         (session.state == EDialogState::Showing && Following(session) >= 0));

	int32 left = static_cast<int32>(session.revealed);
	for (const std::string& line : PageLines(session))
	{
		view.lines.push_back(DialogTextPrefix(line, std::max(0, left)));
		left -= DialogTextLength(line);
	}

	if (session.state == EDialogState::Choosing && IsRead(session))
	{
		// Bounded by what is filled: a port may ask for the view while the line is being loaded.
		for (size_t i = 0; i < std::min({node.choices.size(), session.enabled.size(), session.choiceLines.size()}); ++i)
		{
			const bool enabled = session.enabled[i];
			if (!enabled && node.choices[i].hideWhenDisabled)
			{
				continue;
			}
			const int32 index = static_cast<int32>(i);
			view.choices.push_back(
				{index, node.choices[i].id, session.choiceLines[i], enabled, index == session.selected});
		}
	}

	if (node.speakerId.empty())
	{
		return view;
	}
	const auto found = speakers.find(node.speakerId);
	if (found == speakers.end())
	{
		view.speakerName = node.speakerId;
		return view;
	}
	const FDialogSpeaker& speaker = found->second;
	view.speakerName = speaker.nameId.empty() ? speaker.id : Fill(session, Resolve(speaker.nameId, nullptr));

	const EDialogSlot slot = node.slot == EDialogSlot::Default ? speaker.slot : node.slot;
	auto portrait = speaker.portraits.find(node.expression);
	if (portrait == speaker.portraits.end())
	{
		portrait = speaker.portraits.find(FName());
	}
	if (portrait != speaker.portraits.end() && slot != EDialogSlot::None && !session.speakerGone &&
	    !session.portraitHidden)
	{
		view.portraitVisible = true;
		view.portraitId = portrait->second;
		view.slot = slot == EDialogSlot::Default ? EDialogSlot::Left : slot;
	}
	return view;
}
