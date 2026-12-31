#pragma once
#include "Core/DialogDefinition.h"

// Checks a definition before it can run. Errors stop registration; warnings do not.

enum class EDialogIssue : uint8
{
	EmptyId,
	NoNodes,
	DuplicateNode,
	UnknownTarget,
	BlankText,
	NoWayOut, // a loop (or node) with no path to the end
	AutoLoop, // a loop that needs no input
	Unreachable,
	UnknownSpeaker
};

struct FDialogIssue
{
	EDialogIssue type = EDialogIssue::EmptyId;
	FName nodeId;
	std::string message;
};

struct DIALOG_API FDialogReport
{
	std::vector<FDialogIssue> errors;
	std::vector<FDialogIssue> warnings;

	bool IsValid() const { return errors.empty(); }
	bool HasError(EDialogIssue type) const;
	bool HasWarning(EDialogIssue type) const;
};

// `speakers` may be null: speaker ids are then not checked.
DIALOG_API FDialogReport ValidateDialog(const FDialogDefinition& definition,
                                        const std::vector<FName>* speakers = nullptr);
