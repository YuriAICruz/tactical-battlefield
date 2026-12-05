#pragma once
#include "Platform/CoreTypes.h"

// Text mode: an ordered list of pages the player advances through (intro, chapter story, ending).
// The DLL only runs the sequence (current page, advance, skip, finish). It never stores or renders text:
// a page carries a textId that the client resolves (Lua table, localisation file...).

enum class ETextSequenceState : uint8
{
	NotStarted,
	Showing,
	Finished
};

struct BATTLEFIELD_API FTextPage
{
	FName textId; // client data id, never interpreted
	std::map<FName, int32> params; // opaque, client-defined (background, music, pace...)
};

class BATTLEFIELD_API FTextSequence
{
public:
	// Both callbacks fire after the state is updated, so they may read GetCurrentPage()/GetState().
	// The page reference is valid only during the call.
	std::function<void(const FTextPage&, int32 index)> OnPageShown;
	std::function<void()> OnFinished; // after the last page, or after Skip

	bool AddPage(const FTextPage& page); // false: empty textId, or already started
	bool Start(); // shows page 0; false if empty or already started
	bool Advance(); // next page, or Finished after the last; false unless Showing
	bool Skip(); // jumps to Finished; false unless Showing
	void Reset(); // back to NotStarted, pages are kept

	const FTextPage* GetCurrentPage() const; // nullptr unless Showing
	ETextSequenceState GetState() const;
	int32 GetPageIndex() const; // -1 when none
	int32 GetPageCount() const;

private:
	enum class EStep : uint8 { Advance, Skip };

	bool Run(EStep step);
	void Apply(EStep step);
	void ShowCurrent();
	void DrainQueue();

	std::vector<FTextPage> mPages;
	ETextSequenceState mState = ETextSequenceState::NotStarted;
	int32 mIndex = -1;
	bool mDispatching = false; // true while a callback may be running
	std::vector<EStep> mQueue; // Advance/Skip requested from inside a callback
};
