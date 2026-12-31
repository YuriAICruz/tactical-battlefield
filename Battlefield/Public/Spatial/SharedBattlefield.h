#pragma once
#include "Spatial/Battlefield.h"
#include <mutex>
#include <shared_mutex>

// A battlefield used from several threads: many readers or one writer. Every write is a transaction.
// The callbacks and the battlefield's listeners run under the lock, so they must not call this object again, and
// they must not keep references or pointers into the battlefield. FGrid path searches on GetGrid() are not safe
// here; use FBattlefield's.
class FSharedBattlefield
{
public:
	FSharedBattlefield() = default;

	explicit FSharedBattlefield(const FBattlefield& field) :
		mField(field)
	{
	}

	template <typename FReader>
	auto Read(FReader&& reader) const
	{
		std::shared_lock lock(mMutex);
		return reader(static_cast<const FBattlefield&>(mField));
	}

	bool Write(const std::function<bool(FBattlefield&)>& edits)
	{
		std::unique_lock lock(mMutex);
		return mField.Transact(edits);
	}

	// An independent copy to work on without the lock.
	FBattlefield Snapshot() const
	{
		std::shared_lock lock(mMutex);
		return mField;
	}

private:
	mutable std::shared_mutex mMutex;
	FBattlefield mField;
};
