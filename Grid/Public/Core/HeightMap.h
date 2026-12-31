#pragma once
#include "Core/Grid.h"
#include "Math/Vector.h"
#include <vector>

// Heights of a width x height grid, stored on the cell corners: (width + 1) x (height + 1) values. Neighbouring
// cells share their corners, so borders always match. A corner holds whole steps (int16); one step is GetStepSize()
// world units high. A cell is flat when its four corners are equal; two touching flat cells of different height need
// a sloped cell between them.
class GRID_API FHeightMap
{
public:
	using FCoord = FGrid::FGridCoordinate;

	FHeightMap() : FHeightMap(0, 0) {}
	FHeightMap(uint16 width, uint16 height, float stepSize = 1.0f);

	uint16 GetWidth() const { return mWidth; }
	uint16 GetHeight() const { return mHeight; }
	float GetStepSize() const { return mStepSize; }
	bool SetStepSize(float stepSize); // must be > 0; stored steps do not change

	bool IsCorner(int32 x, int32 y) const; // 0..width, 0..height
	bool IsCell(int32 x, int32 y) const;
	int16 GetCorner(int32 x, int32 y) const; // 0 outside
	bool SetCorner(int32 x, int32 y, int16 steps);
	const std::vector<int16>& GetCorners() const { return mCorners; } // row-major
	bool SetCorners(const std::vector<int16>& corners); // false for a wrong size

	// The distinct corners of the given cells (cells outside are skipped).
	std::vector<FCoord> CornersOf(const std::vector<FCoord>& cells) const;
	// Makes the cell flat at `steps`. Its corners are shared, so the neighbours slope towards it.
	bool SetCellSteps(int32 x, int32 y, int16 steps);
	void SetRegion(const std::vector<FCoord>& cells, int16 steps); // flat at `steps`
	void RaiseRegion(const std::vector<FCoord>& cells, int32 delta); // saturates at the int16 limits

	float GetCellHeight(int32 x, int32 y) const; // mean of the four corners in world units; 0 outside
	bool GetCellRange(int32 x, int32 y, float& low, float& high) const;
	// Bilinear height at a continuous position in tile units (cell (0,0) covers 0..1). Clamped to the map.
	float Sample(float x, float y) const;
	std::vector<float> ToElevationMap() const; // cell heights, row-major

	// Inclination from the centre of one cell to another, in degrees; positive is uphill. 0 for a bad pair.
	float GetSlopeBetween(const FCoord& from, const FCoord& to, float tileSize = 1.0f) const;
	// Steepest inclination inside a cell (along its edges and across it), in degrees.
	float GetCellSlope(int32 x, int32 y, float tileSize = 1.0f) const;
	// Height change per tile unit along x and y (z is 0).
	FVector GetGradient(int32 x, int32 y, float tileSize = 1.0f) const;
	// Cells at least `minDegrees` steep: cliffs, walls and abrupt drops.
	std::vector<FCoord> FindSteepCells(float minDegrees, float tileSize = 1.0f) const;
	// Cells whose height lies in [low, high].
	std::vector<FCoord> FindCellsBetween(float low, float high) const;

	// World position of a cell centre: x and y in tileSize units, z the cell height.
	FVector CellToWorld(const FCoord& cell, float tileSize) const;

	// For separately managed sections: copies this map's east (or south) corner line onto the neighbour's west (or
	// north) line. False when the shared sides have different lengths or step sizes.
	bool StitchEast(FHeightMap& east) const;
	bool StitchSouth(FHeightMap& south) const;

private:
	size_t CornerIndex(int32 x, int32 y) const { return static_cast<size_t>(y) * (mWidth + 1u) + x; }

	uint16 mWidth = 0;
	uint16 mHeight = 0;
	float mStepSize = 1.0f;
	std::vector<int16> mCorners;
};
