#pragma once
#include "Platform/CoreTypes.h"

// Campaign: an ordered list of nodes (text, conversation, skirmish...) the client walks through. The DLL only
// sequences the nodes (current node, next-node rule, completed ids, attribute bag, save/restore data). It never
// looks at what a node contains: `resource` is a client data id. It owns no grid and no battle; the client
// forwards the result of a node (for example FBattleController::OnWinnerDeclared) to CompleteNode.

enum class ECampaignNodeKind : uint8
{
	Text,
	Conversation,
	Skirmish,
	Custom
};

enum class ECampaignOutcome : uint8
{
	Completed,
	Victory,
	Defeat
};

enum class ECampaignState : uint8
{
	NotStarted,
	InNode,
	Finished,
	Failed
};

struct BATTLEFIELD_API FCampaignNode
{
	FName id; // unique in the campaign
	ECampaignNodeKind kind = ECampaignNodeKind::Text;
	FName resource; // client data id (text, talk, map...), never interpreted
	std::map<FName, int32> params; // opaque, client-defined
	FName onVictory; // optional: next node on Completed/Victory (empty = next in list)
	FName onDefeat; // optional: next node on Defeat (empty = campaign Failed)
};

class BATTLEFIELD_API FCampaign
{
public:
	// All callbacks fire after the state is updated, so they may read GetCurrentNode()/GetState().
	// The node reference is valid only during the call.
	std::function<void(const FCampaignNode&)> OnNodeEntered;
	std::function<void(const FCampaignNode&, ECampaignOutcome)> OnNodeCompleted; // before OnNodeEntered/Finished/Failed
	std::function<void()> OnCampaignFinished; // last node completed
	std::function<void(const FCampaignNode&)> OnCampaignFailed; // Defeat with no onDefeat route (the defeated node)

	bool AddNode(const FCampaignNode& node); // false: empty or duplicate id, already started, or called from a callback
	bool Start(); // validates routes, enters the first node; false if empty, started, route invalid or from a callback
	bool CompleteNode(ECampaignOutcome outcome); // finishes the current node, enters the next; false (no change) if not valid
	bool GotoNode(const FName& id); // explicit jump while InNode; does not complete the current node; false if unknown id
	void Reset(); // back to NotStarted; nodes are kept, completed ids, attributes and queue are cleared

	const FCampaignNode* GetCurrentNode() const; // nullptr unless InNode
	ECampaignState GetState() const;
	int32 GetNodeIndex() const; // position in the list, -1 unless InNode
	int32 GetNodeCount() const;
	bool IsNodeCompleted(const FName& id) const; // true once CompleteNode finished it (any outcome)

	void SetAttribute(const FName& key, int32 value);
	int32 GetAttribute(const FName& key, int32 fallback = 0) const;

	// Save and load: plain data, no pointers. The DLL does not write files.
	struct FSnapshot
	{
		ECampaignState state = ECampaignState::NotStarted;
		FName currentNode; // only set (and required) when state is InNode
		std::vector<FName> completed; // in completion order
		std::map<FName, int32> attributes;
	};
	FSnapshot Save() const;
	// Replaces state, completed ids and attributes. InNode re-enters the saved node (fires OnNodeEntered).
	// False, with nothing changed, if an id is unknown, the snapshot is inconsistent, a route is invalid,
	// or it is called from a callback.
	bool Restore(const FSnapshot& snapshot);

private:
	struct FStep
	{
		enum class EKind : uint8 { Complete, Goto };
		EKind kind = EKind::Complete;
		ECampaignOutcome outcome = ECampaignOutcome::Completed;
		int32 target = -1;
	};

	bool RoutesValid() const;
	bool Run(const FStep& step);
	bool CanApply(const FStep& step) const;
	void Apply(const FStep& step);
	void EnterCurrent();
	void DrainQueue();
	void MarkCompleted(const FName& id);

	std::vector<FCampaignNode> mNodes;
	std::map<FName, int32> mIndexById;
	std::vector<FName> mCompleted;
	std::map<FName, int32> mAttributes;
	ECampaignState mState = ECampaignState::NotStarted;
	int32 mCurrent = -1;
	bool mDispatching = false; // true while a callback may be running
	uint32 mEpoch = 0; // bumped by Reset, so a Reset made inside a callback stops the running operation
	std::vector<FStep> mQueue; // calls made from inside a callback
};
