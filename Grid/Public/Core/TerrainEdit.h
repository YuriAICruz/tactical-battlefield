#pragma once
#include "Core/HeightMap.h"
#include "Math/GridShapes.h"
#include <vector>

enum class ESmoothing : uint8
{
	Average, // the corner and its four neighbours
	Weighted, // 3 x 3, nearer corners count more
	Median // middle value of 3 x 3; removes spikes and keeps cliffs
};

enum class ELevelCurve : uint8
{
	Linear,
	Smooth // flat at the points, steeper half way
};

// Cells share corners, so changing a cell also tilts its neighbours.
enum class EEditBoundary : uint8
{
	Shared, // every corner of the selected cells may change
	Locked // only corners whose cells are all selected: nothing outside the selection changes
};

struct FTerrainBrush
{
	EDistanceMetric shape = EDistanceMetric::Euclidean; // Chebyshev = square, Manhattan = diamond
	int32 radius = 0; // cells around the centre
	int32 steps = 1; // height steps per stroke; negative lowers
	float strength = 1.0f; // 0..1
	bool falloff = false; // weaker towards the rim
};

struct FLevelPoint
{
	FHeightMap::FCoord cell;
	int16 steps = 0;
};

struct FCornerChange
{
	int32 x = 0;
	int32 y = 0;
	int16 before = 0;
	int16 after = 0;
};

// Committed edits, for undo and redo. Only the last kMaxSteps are kept.
class GRID_API FTerrainHistory
{
public:
	static constexpr int32 kMaxSteps = 100;

	void Push(std::vector<FCornerChange> changes); // drops what could be redone; empty edits are ignored
	bool CanUndo() const { return !mUndo.empty(); }
	bool CanRedo() const { return !mRedo.empty(); }
	// False when there is nothing, or `map` no longer holds what the edit left there.
	bool Undo(FHeightMap& map);
	bool Redo(FHeightMap& map);
	void Clear();

private:
	friend class FTerrainCodec;
	std::vector<std::vector<FCornerChange>> mUndo;
	std::vector<std::vector<FCornerChange>> mRedo;
};

// Edits a copy of a height map. The copy is the preview; nothing else changes until Commit.
// The tools return false, changing nothing, for bad arguments. Cells outside the map are skipped.
class GRID_API FTerrainEditSession
{
public:
	using FCoord = FHeightMap::FCoord;

	explicit FTerrainEditSession(const FHeightMap& base);

	void SetBoundary(EEditBoundary boundary) { mBoundary = boundary; }
	const FHeightMap& GetPreview() const { return mPreview; }
	std::vector<FCornerChange> GetChanges() const;
	std::vector<FCoord> GetChangedCells() const;
	bool IsDirty() const { return mPreview.GetCorners() != mBase.GetCorners(); }

	bool SetCells(const std::vector<FCoord>& cells, int16 steps);
	bool Raise(const std::vector<FCoord>& cells, int32 delta);
	bool Flatten(const std::vector<FCoord>& cells, int16 steps, float strength = 1.0f);
	bool Smooth(const std::vector<FCoord>& cells, ESmoothing method, float strength = 1.0f, int32 passes = 1);
	// Slopes the selection through two or more points, in order, following the nearest stretch.
	bool Level(const std::vector<FCoord>& cells, const std::vector<FLevelPoint>& points,
	           ELevelCurve curve = ELevelCurve::Linear);
	bool Brush(const FCoord& center, const FTerrainBrush& brush);
	std::vector<FCoord> BrushCells(const FCoord& center, const FTerrainBrush& brush) const;

	// False when `target` is not the map the session started from. Afterwards the session goes on from the result.
	bool Commit(FHeightMap& target, FTerrainHistory* history = nullptr);
	void Cancel(); // the preview becomes the starting map again

private:
	std::vector<FCoord> Corners(const std::vector<FCoord>& cells) const;

	FHeightMap mBase;
	FHeightMap mPreview;
	EEditBoundary mBoundary = EEditBoundary::Shared;
};
