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
	if (definition.scripted)
	{
		return false;
	}
	// Choices always wait for the player, even on a node without text.
	return !node.choices.empty() || (!node.actionOnly && node.autoSeconds < 0.0f);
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

// The nodes with a path to the end: a walk backwards from the end. No recursion, linear in the size of the graph.
std::vector<bool> NodesThatCanEnd(const FGraph& graph)
{
	const size_t count = graph.edges.size();
	std::vector<std::vector<int32>> sources(count);
	std::vector<bool> ends(count, false);
	std::vector<int32> open;
	for (size_t i = 0; i < count; ++i)
	{
		for (int32 next : graph.edges[i])
		{
			if (next != kEnd)
			{
				sources[static_cast<size_t>(next)].push_back(static_cast<int32>(i));
			}
			else if (!ends[i])
			{
				ends[i] = true;
				open.push_back(static_cast<int32>(i));
			}
		}
	}
	while (!open.empty())
	{
		const int32 node = open.back();
		open.pop_back();
		for (int32 source : sources[static_cast<size_t>(node)])
		{
			if (!ends[static_cast<size_t>(source)])
			{
				ends[static_cast<size_t>(source)] = true;
				open.push_back(source);
			}
		}
	}
	return ends;
}

// A node on a loop that can be walked without ever waiting for the player, or -1. Kahn's algorithm on the nodes that
// need no input: whatever cannot be peeled off is on (or behind) such a loop.
int32 FindAutoLoop(const FDialogDefinition& definition, const FGraph& graph)
{
	const size_t count = graph.edges.size();
	std::vector<bool> automatic(count);
	std::vector<int32> incoming(count, 0);
	for (size_t i = 0; i < count; ++i)
	{
		automatic[i] = !NeedsInput(definition, definition.nodes[i]);
	}
	for (size_t i = 0; i < count; ++i)
	{
		for (int32 next : graph.edges[i])
		{
			if (automatic[i] && next != kEnd && automatic[static_cast<size_t>(next)])
			{
				++incoming[static_cast<size_t>(next)];
			}
		}
	}

	std::vector<int32> open;
	for (size_t i = 0; i < count; ++i)
	{
		if (automatic[i] && incoming[i] == 0)
		{
			open.push_back(static_cast<int32>(i));
		}
	}
	while (!open.empty())
	{
		const size_t node = static_cast<size_t>(open.back());
		open.pop_back();
		automatic[node] = false; // peeled off
		for (int32 next : graph.edges[node])
		{
			if (next != kEnd && automatic[static_cast<size_t>(next)] && --incoming[static_cast<size_t>(next)] == 0)
			{
				open.push_back(next);
			}
		}
	}

	const auto left = std::find(automatic.begin(), automatic.end(), true);
	return left == automatic.end() ? -1 : static_cast<int32>(left - automatic.begin());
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

	const std::vector<bool> ends = NodesThatCanEnd(graph);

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

	const int32 loop = FindAutoLoop(definition, graph);
	if (loop >= 0)
	{
		const FName& id = definition.nodes[static_cast<size_t>(loop)].id;
		error(EDialogIssue::AutoLoop, id, "a loop through or after '" + id + "' needs no input");
	}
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
	}
	return report;
}
