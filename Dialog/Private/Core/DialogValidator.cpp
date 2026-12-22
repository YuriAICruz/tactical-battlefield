#include "Core/DialogValidator.h"

#include <algorithm>
#include <set>

namespace
{
constexpr int32 kEnd = -1;

struct FGraph
{
	std::vector<std::vector<int32>> edges; // node -> nodes (kEnd = the dialogue ends)
};

bool IsBlank(const std::string& text)
{
	return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

// A node waits for the player when it shows text that does not advance by itself, or offers choices.
bool NeedsInput(const FDialogDefinition& definition, const FDialogNode& node)
{
	if (node.actionOnly || definition.scripted)
	{
		return false;
	}
	return !node.choices.empty() || node.autoSeconds < 0.0f;
}

FGraph BuildGraph(const FDialogDefinition& definition, const std::map<FName, int32>& ids)
{
	const int32 count = static_cast<int32>(definition.nodes.size());
	auto target = [&](const FName& name) {
		const auto found = ids.find(name);
		return name.empty() || found == ids.end() ? kEnd : found->second;
	};

	FGraph graph;
	graph.edges.resize(static_cast<size_t>(count));
	for (int32 i = 0; i < count; ++i)
	{
		const FDialogNode& node = definition.nodes[static_cast<size_t>(i)];
		std::vector<int32>& out = graph.edges[static_cast<size_t>(i)];
		if (!node.choices.empty())
		{
			for (const FDialogChoice& choice : node.choices)
			{
				out.push_back(target(choice.next));
			}
			if (!node.fallback.empty())
			{
				out.push_back(target(node.fallback));
			}
			continue;
		}
		for (const FDialogBranch& branch : node.branches)
		{
			out.push_back(target(branch.next));
		}
		if (node.end)
		{
			out.push_back(kEnd);
		}
		else if (!node.next.empty())
		{
			out.push_back(target(node.next));
		}
		else
		{
			out.push_back(i + 1 < count ? i + 1 : kEnd);
		}
	}
	return graph;
}

// True when a loop can be walked using only nodes that never wait for the player.
bool HasAutoLoop(const FDialogDefinition& definition, const FGraph& graph, int32 node, std::vector<uint8>& colour)
{
	if (NeedsInput(definition, definition.nodes[static_cast<size_t>(node)]))
	{
		return false;
	}
	if (colour[static_cast<size_t>(node)] != 0)
	{
		return colour[static_cast<size_t>(node)] == 1;
	}
	colour[static_cast<size_t>(node)] = 1;
	for (int32 next : graph.edges[static_cast<size_t>(node)])
	{
		if (next != kEnd && HasAutoLoop(definition, graph, next, colour))
		{
			return true;
		}
	}
	colour[static_cast<size_t>(node)] = 2;
	return false;
}
}

bool FDialogReport::HasError(EDialogIssue type) const
{
	return std::any_of(errors.begin(), errors.end(), [type](const FDialogIssue& i) { return i.type == type; });
}

bool FDialogReport::HasWarning(EDialogIssue type) const
{
	return std::any_of(warnings.begin(), warnings.end(), [type](const FDialogIssue& i) { return i.type == type; });
}

FDialogReport ValidateDialog(const FDialogDefinition& definition, const std::vector<FName>* speakers)
{
	FDialogReport report;
	auto error = [&report](EDialogIssue type, const FName& node, std::string message) {
		report.errors.push_back({type, node, std::move(message)});
	};
	auto warning = [&report](EDialogIssue type, const FName& node, std::string message) {
		report.warnings.push_back({type, node, std::move(message)});
	};

	if (definition.id.empty())
	{
		error(EDialogIssue::EmptyId, {}, "the dialogue has no id");
	}
	if (definition.nodes.empty())
	{
		error(EDialogIssue::NoNodes, {}, "the dialogue has no nodes");
		return report;
	}

	std::map<FName, int32> ids;
	for (size_t i = 0; i < definition.nodes.size(); ++i)
	{
		const FName& id = definition.nodes[i].id;
		if (id.empty())
		{
			error(EDialogIssue::EmptyId, {}, "node " + std::to_string(i) + " has no id");
		}
		else if (!ids.emplace(id, static_cast<int32>(i)).second)
		{
			error(EDialogIssue::DuplicateNode, id, "duplicate node id '" + id + "'");
		}
	}

	for (const FDialogNode& node : definition.nodes)
	{
		auto check = [&](const FName& name) {
			if (!name.empty() && ids.count(name) == 0)
			{
				error(EDialogIssue::UnknownTarget, node.id, "node '" + node.id + "' points to unknown '" + name + "'");
			}
		};
		check(node.next);
		check(node.fallback);
		for (const FDialogChoice& choice : node.choices)
		{
			check(choice.next);
		}
		for (const FDialogBranch& branch : node.branches)
		{
			check(branch.next);
		}

		if (!node.actionOnly && IsBlank(node.textId))
		{
			error(EDialogIssue::BlankText, node.id, "node '" + node.id + "' has no text and is not action-only");
		}
		if (speakers && !node.speakerId.empty() &&
		    std::find(speakers->begin(), speakers->end(), node.speakerId) == speakers->end())
		{
			warning(EDialogIssue::UnknownSpeaker, node.id, "unknown speaker '" + node.speakerId + "'");
		}
	}

	if (!report.errors.empty())
	{
		return report;
	}

	const FGraph graph = BuildGraph(definition, ids);
	const size_t count = definition.nodes.size();

	// Nodes with a path to the end: grow the set backwards until it stops changing.
	std::vector<bool> ends(count, false);
	for (bool changed = true; changed;)
	{
		changed = false;
		for (size_t i = 0; i < count; ++i)
		{
			for (int32 next : graph.edges[i])
			{
				if (!ends[i] && (next == kEnd || ends[static_cast<size_t>(next)]))
				{
					ends[i] = true;
					changed = true;
				}
			}
		}
	}

	std::vector<bool> reached(count, false);
	std::vector<int32> open{0};
	reached[0] = true;
	while (!open.empty())
	{
		const int32 node = open.back();
		open.pop_back();
		for (int32 next : graph.edges[static_cast<size_t>(node)])
		{
			if (next != kEnd && !reached[static_cast<size_t>(next)])
			{
				reached[static_cast<size_t>(next)] = true;
				open.push_back(next);
			}
		}
	}

	std::vector<uint8> colour(count, 0);
	bool autoLoop = false;
	for (size_t i = 0; i < count; ++i)
	{
		const FName& id = definition.nodes[i].id;
		if (!reached[i])
		{
			warning(EDialogIssue::Unreachable, id, "node '" + id + "' is never reached");
		}
		else if (!ends[i])
		{
			error(EDialogIssue::NoWayOut, id, "node '" + id + "' has no path to the end");
		}
		if (!autoLoop && HasAutoLoop(definition, graph, static_cast<int32>(i), colour))
		{
			autoLoop = true;
			error(EDialogIssue::AutoLoop, id, "a loop through '" + id + "' needs no input");
		}
	}
	return report;
}
