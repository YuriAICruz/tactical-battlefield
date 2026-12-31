#pragma once
#include "Core/DialogManager.h"
#include "Framework/AutomationShim.h"

// Short builders for test dialogues. Test names carry the id of the expected test they cover (T1..T120).

#define DIALOG_TEST(Name, Pretty) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(F##Name, "Hellmarch.Dialog." Pretty, \
	                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool F##Name::RunTest(const FString& Parameters)

namespace DialogTest
{
inline FDialogNode Line(const std::string& id, const std::string& speaker = "captain")
{
	FDialogNode node;
	node.id = id;
	node.speakerId = speaker;
	node.textId = "text_" + id;
	return node;
}

inline FDialogChoice Choice(const std::string& id, const std::string& next)
{
	FDialogChoice choice;
	choice.id = id;
	choice.textId = "text_" + id;
	choice.next = next;
	return choice;
}

inline FDialogDefinition Dialog(const std::string& id, std::vector<FDialogNode> nodes)
{
	FDialogDefinition definition;
	definition.id = id;
	definition.nodes = std::move(nodes);
	return definition;
}

// Id of the node the session shows, or "" when none.
inline std::string NodeId(const FDialogManager& manager, FDialogSessionId session)
{
	const FDialogNode* node = manager.GetNode(session);
	return node ? node->id : std::string();
}

// Texts by id; language "fr" reads the ids prefixed "fr:".
struct FTexts : IDialogText
{
	std::map<std::string, std::string> entries;

	bool Resolve(const FName& textId, const FName& language, std::string& out) const override
	{
		const auto found = entries.find(language == "fr" ? "fr:" + textId : textId);
		if (found == entries.end())
		{
			return false;
		}
		out = found->second;
		return true;
	}
};

struct FWorld : IDialogWorld
{
	std::vector<std::string> gone;

	bool IsAvailable(const FName& id) const override
	{
		for (const std::string& name : gone)
		{
			if (name == id)
			{
				return false;
			}
		}
		return true;
	}
};

// Game state by "source/key".
struct FGameState : IDialogState
{
	std::map<std::string, FDialogValue> values;

	bool Query(const FName& source, const FName& key, FDialogValue& out) const override
	{
		const auto found = values.find(source + "/" + key);
		if (found == values.end())
		{
			return false;
		}
		out = found->second;
		return true;
	}
};

inline FDialogCondition When(const std::string& source, const std::string& key, EDialogCompare compare, int64 value)
{
	return {source, key, compare, FDialogValue::Number(value)};
}

// Events as "type:node" (":choice" added for a choice).
struct FLog
{
	std::vector<std::string> events;

	void Watch(FDialogManager& manager)
	{
		manager.Subscribe([this](const FDialogEvent& event) {
			const char* names[] = {"start", "line", "done", "choice", "finish", "cancel", "error"};
			std::string text = names[static_cast<int>(event.type)] + (":" + event.nodeId);
			events.push_back(event.choiceId.empty() ? text : text + ":" + event.choiceId);
		});
	}

	std::string All() const
	{
		std::string all;
		for (const std::string& event : events)
		{
			all += (all.empty() ? "" : " ") + event;
		}
		return all;
	}
};

// Game actions as "type:key:number"; remembers the tokens to complete.
struct FActions : IDialogActions
{
	std::vector<std::string> calls;
	std::vector<uint64> tokens;

	void Execute(uint32, const FDialogAction& action, uint64 token) override
	{
		calls.push_back(action.type + ":" + action.key + ":" + std::to_string(action.value.number));
		if (token != 0)
		{
			tokens.push_back(token);
		}
	}
};

inline FDialogAction Act(const std::string& type, const std::string& key, int64 value = 0)
{
	return {type, key, FDialogValue::Number(value)};
}

inline FDialogSessionId Run(FDialogManager& manager, const FDialogDefinition& definition)
{
	manager.Register(definition);
	const FDialogSessionId session = manager.Create(definition.id);
	manager.Start(session);
	return session;
}
}
