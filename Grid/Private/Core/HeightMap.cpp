#include "Core/HeightMap.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
	int16 Saturate(int64 value)
	{
		return static_cast<int16>(std::clamp<int64>(value, INT16_MIN, INT16_MAX));
	}

	float ToDegrees(float rise, float run)
	{
		return std::atan2(rise, run) * 180.0f / std::numbers::pi_v<float>;
	}
}

FHeightMap::FHeightMap(uint16 width, uint16 height, float stepSize) :
	mWidth(width),
	mHeight(height),
	mStepSize(stepSize > 0.0f ? stepSize : 1.0f),
	mCorners((width + size_t{1}) * (height + size_t{1}), 0)
{
}

bool FHeightMap::SetStepSize(float stepSize)
{
	if (!(stepSize > 0.0f))
	{
		return false;
	}
	mStepSize = stepSize;
	return true;
}

bool FHeightMap::IsCorner(int32 x, int32 y) const
{
	return x >= 0 && y >= 0 && x <= mWidth && y <= mHeight;
}

bool FHeightMap::IsCell(int32 x, int32 y) const
{
	return x >= 0 && y >= 0 && x < mWidth && y < mHeight;
}

int16 FHeightMap::GetCorner(int32 x, int32 y) const
{
	return IsCorner(x, y) ? mCorners[CornerIndex(x, y)] : int16{0};
}

bool FHeightMap::SetCorner(int32 x, int32 y, int16 steps)
{
	if (!IsCorner(x, y))
	{
		return false;
	}
	mCorners[CornerIndex(x, y)] = steps;
	return true;
}

bool FHeightMap::SetCorners(const std::vector<int16>& corners)
{
	if (corners.size() != mCorners.size())
	{
		return false;
	}
	mCorners = corners;
	return true;
}

std::vector<FHeightMap::FCoord> FHeightMap::CornersOf(const std::vector<FCoord>& cells) const
{
	std::vector<bool> used(mCorners.size(), false);
	std::vector<FCoord> corners;
	for (const FCoord& cell : cells)
	{
		if (!IsCell(cell.x, cell.y))
		{
			continue;
		}
		for (int32 dy = 0; dy <= 1; ++dy)
		{
			for (int32 dx = 0; dx <= 1; ++dx)
			{
				const size_t index = CornerIndex(cell.x + dx, cell.y + dy);
				if (!used[index])
				{
					used[index] = true;
					corners.emplace_back(cell.x + dx, cell.y + dy);
				}
			}
		}
	}
	return corners;
}

bool FHeightMap::SetCellSteps(int32 x, int32 y, int16 steps)
{
	if (!IsCell(x, y))
	{
		return false;
	}
	SetRegion({{x, y}}, steps);
	return true;
}

void FHeightMap::SetRegion(const std::vector<FCoord>& cells, int16 steps)
{
	for (const FCoord& corner : CornersOf(cells))
	{
		mCorners[CornerIndex(corner.x, corner.y)] = steps;
	}
}

void FHeightMap::RaiseRegion(const std::vector<FCoord>& cells, int32 delta)
{
	for (const FCoord& corner : CornersOf(cells))
	{
		int16& value = mCorners[CornerIndex(corner.x, corner.y)];
		value = Saturate(static_cast<int64>(value) + delta);
	}
}

float FHeightMap::GetCellHeight(int32 x, int32 y) const
{
	if (!IsCell(x, y))
	{
		return 0.0f;
	}
	const int32 sum = GetCorner(x, y) + GetCorner(x + 1, y) + GetCorner(x, y + 1) + GetCorner(x + 1, y + 1);
	return static_cast<float>(sum) * 0.25f * mStepSize;
}

bool FHeightMap::GetCellRange(int32 x, int32 y, float& low, float& high) const
{
	if (!IsCell(x, y))
	{
		return false;
	}
	const auto [min, max] = std::minmax({GetCorner(x, y), GetCorner(x + 1, y), GetCorner(x, y + 1),
	                                     GetCorner(x + 1, y + 1)});
	low = min * mStepSize;
	high = max * mStepSize;
	return true;
}

float FHeightMap::Sample(float x, float y) const
{
	if (mWidth == 0 || mHeight == 0 || std::isnan(x) || std::isnan(y))
	{
		return 0.0f;
	}
	x = std::clamp(x, 0.0f, static_cast<float>(mWidth));
	y = std::clamp(y, 0.0f, static_cast<float>(mHeight));
	const int32 cx = std::min(static_cast<int32>(x), mWidth - 1);
	const int32 cy = std::min(static_cast<int32>(y), mHeight - 1);
	const float fx = x - static_cast<float>(cx);
	const float fy = y - static_cast<float>(cy);
	const float top = std::lerp(static_cast<float>(GetCorner(cx, cy)), static_cast<float>(GetCorner(cx + 1, cy)), fx);
	const float bottom = std::lerp(static_cast<float>(GetCorner(cx, cy + 1)),
	                               static_cast<float>(GetCorner(cx + 1, cy + 1)), fx);
	return std::lerp(top, bottom, fy) * mStepSize;
}

std::vector<float> FHeightMap::ToElevationMap() const
{
	std::vector<float> map;
	map.reserve(static_cast<size_t>(mWidth) * mHeight);
	for (int32 y = 0; y < mHeight; ++y)
	{
		for (int32 x = 0; x < mWidth; ++x)
		{
			map.push_back(GetCellHeight(x, y));
		}
	}
	return map;
}

float FHeightMap::GetSlopeBetween(const FCoord& from, const FCoord& to, float tileSize) const
{
	if (!IsCell(from.x, from.y) || !IsCell(to.x, to.y) || from == to || !(tileSize > 0.0f))
	{
		return 0.0f;
	}
	const float run = std::hypot(static_cast<float>(to.x - from.x), static_cast<float>(to.y - from.y)) * tileSize;
	return ToDegrees(GetCellHeight(to.x, to.y) - GetCellHeight(from.x, from.y), run);
}

float FHeightMap::GetCellSlope(int32 x, int32 y, float tileSize) const
{
	if (!IsCell(x, y) || !(tileSize > 0.0f))
	{
		return 0.0f;
	}
	const float a = GetCorner(x, y) * mStepSize;
	const float b = GetCorner(x + 1, y) * mStepSize;
	const float c = GetCorner(x, y + 1) * mStepSize;
	const float d = GetCorner(x + 1, y + 1) * mStepSize;
	const float edge = std::max({std::abs(a - b), std::abs(c - d), std::abs(a - c), std::abs(b - d)});
	const float diagonal = std::max(std::abs(a - d), std::abs(b - c));
	return std::max(ToDegrees(edge, tileSize), ToDegrees(diagonal, tileSize * std::numbers::sqrt2_v<float>));
}

FVector FHeightMap::GetGradient(int32 x, int32 y, float tileSize) const
{
	if (!IsCell(x, y) || !(tileSize > 0.0f))
	{
		return FVector(0.0f, 0.0f, 0.0f);
	}
	const float a = GetCorner(x, y) * mStepSize;
	const float b = GetCorner(x + 1, y) * mStepSize;
	const float c = GetCorner(x, y + 1) * mStepSize;
	const float d = GetCorner(x + 1, y + 1) * mStepSize;
	return FVector((b - a + d - c) * 0.5f / tileSize, (c - a + d - b) * 0.5f / tileSize, 0.0f);
}

std::vector<FHeightMap::FCoord> FHeightMap::FindSteepCells(float minDegrees, float tileSize) const
{
	std::vector<FCoord> cells;
	for (int32 y = 0; y < mHeight; ++y)
	{
		for (int32 x = 0; x < mWidth; ++x)
		{
			if (GetCellSlope(x, y, tileSize) >= minDegrees)
			{
				cells.emplace_back(x, y);
			}
		}
	}
	return cells;
}

std::vector<FHeightMap::FCoord> FHeightMap::FindCellsBetween(float low, float high) const
{
	std::vector<FCoord> cells;
	for (int32 y = 0; y < mHeight; ++y)
	{
		for (int32 x = 0; x < mWidth; ++x)
		{
			const float height = GetCellHeight(x, y);
			if (height >= low && height <= high)
			{
				cells.emplace_back(x, y);
			}
		}
	}
	return cells;
}

FVector FHeightMap::CellToWorld(const FCoord& cell, float tileSize) const
{
	return FVector((static_cast<float>(cell.x) + 0.5f) * tileSize, (static_cast<float>(cell.y) + 0.5f) * tileSize,
	               GetCellHeight(cell.x, cell.y));
}

bool FHeightMap::StitchEast(FHeightMap& east) const
{
	if (east.mHeight != mHeight || east.mStepSize != mStepSize)
	{
		return false;
	}
	for (int32 y = 0; y <= mHeight; ++y)
	{
		east.SetCorner(0, y, GetCorner(mWidth, y));
	}
	return true;
}

bool FHeightMap::StitchSouth(FHeightMap& south) const
{
	if (south.mWidth != mWidth || south.mStepSize != mStepSize)
	{
		return false;
	}
	for (int32 x = 0; x <= mWidth; ++x)
	{
		south.SetCorner(x, 0, GetCorner(x, mHeight));
	}
	return true;
}
