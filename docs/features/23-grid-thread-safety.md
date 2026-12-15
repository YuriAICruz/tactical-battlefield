# 23 Thread-safe queries

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 29 (concurrent spatial modifications).
Depends on nothing. Size M. Decision D4 (recommended): per-call search context, writes guarded by the caller.

## Problem

`GetWeightedPath`, `GetWeightedDistance`, `GetWeightedNeighbours` and `GetPath` use scratch buffers stored in the grid
(`mGCost`, `mParents`, generation arrays, `mQueue`). The const ones mark them `mutable`, so **two threads reading at
the same time corrupt each other's search**, even with no writer.

## API (proposed)

```cpp
class GRID_API FGridSearchContext   // one per thread or per agent
{
public:
	explicit FGridSearchContext(const FGrid& grid);  // sizes its own buffers
	// same search calls as FGrid, using this context's buffers
	bool GetWeightedPath(...);
	int32 GetWeightedDistance(...);
	void GetWeightedNeighbours(...);
	bool GetPath(...);
};
```

The existing `FGrid` search calls keep working by using one internal context (single-threaded, as today).

## Phases

### Phase 1 — extract the search
* Move the search buffers and `RunWeightedSearch` into `FGridSearchContext`. `FGrid` holds one default context.
  No behaviour change.
* Tests: the whole existing suite unchanged (this is the safety net), plus `Search.ContextMatchesGrid` (same results
  from a context and from the grid on 10 random maps).

### Phase 2 — parallel reads
* Tests (`Concurrency.*`): `ParallelReadersAgree` (8 threads, one context each, 1000 searches each, results equal to a
  single-threaded run), `ContextSizedToGrid` (context on a different grid size is refused).
* Run the suite once under a thread sanitizer build on Linux (documented command); record the result.

### Phase 3 — writers
* Document the rule: changes to the grid need the caller's exclusive lock; readers take a shared lock. Provide an
  optional `FGridLock` (`std::shared_mutex` wrapper) for clients that want it.
* Tests: `WriterWithLockKeepsReadersConsistent` (writer adds and removes walls while readers search under the shared
  lock; every result is a valid path for the grid revision it saw).

## Docs to update
`docs/architecture.md` (threading section), `docs/testing.md`, roadmap status. No Lua manual change (Lua is single-threaded).
