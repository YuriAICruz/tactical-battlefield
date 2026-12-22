#include "Core/TerrainEdit.h"
#include "HeightSteps.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace
{
	constexpr int32 kMaxPasses = 64;

	bool IsStrength(float strength)
	{
		return strength >= 0.0f && strength <= 1.0f; // also refuses NaN
	}

	double Blend(int16 from, double to, float strength)
	{
		return from + (to - from) * strength;
	}

	// The smoothed value of a corner, reading only corners that exist.
	double Smoothed(const FHeightMap& map, int32 x, int32 y, ESmoothing method)
	{
		std::array<int16, 9> values{};
		size_t count = 0;
		double sum = 0.0;
		double weights = 0.0;
		for (int32 dy = -1; dy <= 1; ++dy)
		{
			for (int32 dx = -1; dx <= 1; ++dx)
			{
				if (!map.IsCorner(x + dx, y + dy) || (method == ESmoothing::Average && dx != 0 && dy != 0))
				{
					continue;
				}
				const int16 value = map.GetCorner(x + dx, y + dy);
				const double weight =
					method == ESmoothing::Weighted ? (dx == 0 ? 2.0 : 1.0) * (dy == 0 ? 2.0 : 1.0) : 1.0;
				values[count++] = value;
				sum += value * weight;
				weights += weight;
			}
		}
		if (method == ESmoothing::Median)
		{
			std::sort(values.begin(), values.begin() + count);
			return (values[(count - 1) / 2] + values[count / 2]) * 0.5;
		}
		return sum / weights;
	}

	bool Apply(FHeightMap& map, const std::vector<FCornerChange>& changes, bool forward)
	{
		for (const FCornerChange& change : changes)
		{
			if (!map.IsCorner(change.x, change.y) ||
				map.GetCorner(change.x, change.y) != (forward ? change.before : change.after))
			{
				return false;
			}
		}
		for (const FCornerChange& change : changes)
		{
			map.SetCorner(change.x, change.y, forward ? change.after : change.before);
		}
		return true;
	}
}

void FTerrainHistory::Push(std::vector<FCornerChange> changes)
{
	if (changes.empty())
	{
		return;
	}
	mUndo.push_back(std::move(changes));
	if (mUndo.size() > static_cast<size_t>(kMaxSteps))
	{
		mUndo.erase(mUndo.begin());
	}
	mRedo.clear();
}

bool FTerrainHistory::Undo(FHeightMap& map)
{
	if (mUndo.empty() || !Apply(map, mUndo.back(), false))
	{
		return false;
	}
	mRedo.push_back(std::move(mUndo.back()));
	mUndo.pop_back();
	return true;
}

bool FTerrainHistory::Redo(FHeightMap& map)
{
	if (mRedo.empty() || !Apply(map, mRedo.back(), true))
	{
		return false;
	}
	mUndo.push_back(std::move(mRedo.back()));
	mRedo.pop_back();
	return true;
}

void FTerrainHistory::Clear()
{
	mUndo.clear();
	mRedo.clear();
}

FTerrainEditSession::FTerrainEditSession(const FHeightMap& base) :
	mBase(base),
	mPreview(base)
{
}

std::vector<FCornerChange> FTerrainEditSession::GetChanges() const
{
	std::vector<FCornerChange> changes;
	for (int32 y = 0; y <= mBase.GetHeight(); ++y)
	{
		for (int32 x = 0; x <= mBase.GetWidth(); ++x)
		{
			const int16 before = mBase.GetCorner(x, y);
			const int16 after = mPreview.GetCorner(x, y);
			if (before != after)
			{
				changes.push_back({x, y, before, after});
			}
		}
	}
	return changes;
}

std::vector<FTerrainEditSession::FCoord> FTerrainEditSession::GetChangedCells() const
{
	std::set<std::pair<int32, int32>> cells; // y, x: row-major order
	for (const FCornerChange& change : GetChanges())
	{
		for (int32 y = change.y - 1; y <= change.y; ++y)
		{
			for (int32 x = change.x - 1; x <= change.x; ++x)
			{
				if (mBase.IsCell(x, y))
				{
					cells.emplace(y, x);
				}
			}
		}
	}
	std::vector<FCoord> result;
	for (const auto& [y, x] : cells)
	{
		result.push_back({x, y});
	}
	return result;
}

std::vector<FTerrainEditSession::FCoord> FTerrainEditSession::Corners(const std::vector<FCoord>& cells) const
{
	std::vector<FCoord> corners = mPreview.CornersOf(cells);
	if (mBoundary == EEditBoundary::Shared)
	{
		return corners;
	}
	std::set<std::pair<int32, int32>> selected;
	for (const FCoord& cell : cells)
	{
		selected.emplace(cell.x, cell.y);
	}
	std::erase_if(corners, [&](const FCoord& corner)
	{
		for (int32 y = corner.y - 1; y <= corner.y; ++y)
		{
			for (int32 x = corner.x - 1; x <= corner.x; ++x)
			{
				if (mPreview.IsCell(x, y) && !selected.contains({x, y}))
				{
					return true;
				}
			}
		}
		return false;
	});
	return corners;
}

bool FTerrainEditSession::SetCells(const std::vector<FCoord>& cells, int16 steps)
{
	return Flatten(cells, steps);
}

bool FTerrainEditSession::Raise(const std::vector<FCoord>& cells, int32 delta)
{
	for (const FCoord& corner : Corners(cells))
	{
		mPreview.SetCorner(corner.x, corner.y,
		                   SaturateSteps(static_cast<double>(mPreview.GetCorner(corner.x, corner.y)) + delta));
	}
	return true;
}

bool FTerrainEditSession::Flatten(const std::vector<FCoord>& cells, int16 steps, float strength)
{
	if (!IsStrength(strength))
	{
		return false;
	}
	for (const FCoord& corner : Corners(cells))
	{
		mPreview.SetCorner(corner.x, corner.y,
		                   SaturateSteps(Blend(mPreview.GetCorner(corner.x, corner.y), steps, strength)));
	}
	return true;
}

bool FTerrainEditSession::Smooth(const std::vector<FCoord>& cells, ESmoothing method, float strength, int32 passes)
{
	if (!IsStrength(strength) || passes < 1 || passes > kMaxPasses)
	{
		return false;
	}
	const std::vector<FCoord> corners = Corners(cells);
	FHeightMap from = mPreview;
	for (int32 pass = 0; pass < passes; ++pass)
	{
		// Each pass reads the previous one, so the order of the cells does not matter.
		for (const FCoord& corner : corners)
		{
			const double target = Smoothed(from, corner.x, corner.y, method);
			mPreview.SetCorner(corner.x, corner.y,
			                   SaturateSteps(Blend(from.GetCorner(corner.x, corner.y), target, strength)));
		}
		// Only these corners changed, so only they are carried over.
		for (const FCoord& corner : corners)
		{
			from.SetCorner(corner.x, corner.y, mPreview.GetCorner(corner.x, corner.y));
		}
	}
	return true;
}

bool FTerrainEditSession::Level(const std::vector<FCoord>& cells, const std::vector<FLevelPoint>& points,
                                ELevelCurve curve)
{
	if (points.size() < 2 ||
		std::ranges::any_of(points, [&](const FLevelPoint& p) { return !mPreview.IsCell(p.cell.x, p.cell.y); }))
	{
		return false;
	}
	for (const FCoord& corner : Corners(cells))
	{
		double bestDistance = -1.0;
		double height = 0.0;
		for (size_t i = 1; i < points.size(); ++i)
		{
			// Points are cell centres, in corner coordinates.
			const double ax = points[i - 1].cell.x + 0.5;
			const double ay = points[i - 1].cell.y + 0.5;
			const double dx = points[i].cell.x + 0.5 - ax;
			const double dy = points[i].cell.y + 0.5 - ay;
			const double length = dx * dx + dy * dy;
			double t = length > 0.0 ? std::clamp(((corner.x - ax) * dx + (corner.y - ay) * dy) / length, 0.0, 1.0)
				           : 0.0;
			const double nx = corner.x - (ax + dx * t);
			const double ny = corner.y - (ay + dy * t);
			const double distance = nx * nx + ny * ny;
			if (bestDistance >= 0.0 && distance >= bestDistance)
			{
				continue;
			}
			bestDistance = distance;
			if (curve == ELevelCurve::Smooth)
			{
				t = t * t * (3.0 - 2.0 * t);
			}
			height = points[i - 1].steps + (points[i].steps - points[i - 1].steps) * t;
		}
		mPreview.SetCorner(corner.x, corner.y, SaturateSteps(height));
	}
	return true;
}

std::vector<FTerrainEditSession::FCoord> FTerrainEditSession::BrushCells(const FCoord& center,
                                                                        const FTerrainBrush& brush) const
{
	std::vector<FCoord> cells;
	if (brush.radius < 0 || brush.radius > FGridShapes::kMaxExtent || !mPreview.IsCell(center.x, center.y))
	{
		return cells;
	}
	for (int32 y = std::max(0, center.y - brush.radius);
	     y <= std::min<int32>(mPreview.GetHeight() - 1, center.y + brush.radius); ++y)
	{
		for (int32 x = std::max(0, center.x - brush.radius);
		     x <= std::min<int32>(mPreview.GetWidth() - 1, center.x + brush.radius); ++x)
		{
			// Half a cell of slack makes a round brush look round.
			const double reach = brush.shape == EDistanceMetric::Euclidean ? brush.radius + 0.5 : brush.radius;
			if (FGridShapes::Distance(center, {x, y}, brush.shape) <= reach)
			{
				cells.push_back({x, y});
			}
		}
	}
	return cells;
}

bool FTerrainEditSession::Brush(const FCoord& center, const FTerrainBrush& brush)
{
	if (!IsStrength(brush.strength) || brush.radius < 0 || brush.radius > FGridShapes::kMaxExtent ||
		!mPreview.IsCell(center.x, center.y))
	{
		return false;
	}
	for (const FCoord& corner : Corners(BrushCells(center, brush)))
	{
		double weight = brush.strength;
		if (brush.falloff)
		{
			const double dx = corner.x - (center.x + 0.5);
			const double dy = corner.y - (center.y + 0.5);
			weight *= std::max(0.0, 1.0 - std::sqrt(dx * dx + dy * dy) / (brush.radius + 1.5));
		}
		mPreview.SetCorner(corner.x, corner.y,
		                   SaturateSteps(mPreview.GetCorner(corner.x, corner.y) + brush.steps * weight));
	}
	return true;
}

bool FTerrainEditSession::Commit(FHeightMap& target, FTerrainHistory* history)
{
	if (target.GetWidth() != mBase.GetWidth() || target.GetHeight() != mBase.GetHeight() ||
		target.GetCorners() != mBase.GetCorners())
	{
		return false;
	}
	if (history)
	{
		history->Push(GetChanges());
	}
	target.SetCorners(mPreview.GetCorners());
	mBase = mPreview;
	return true;
}

void FTerrainEditSession::Cancel()
{
	mPreview = mBase;
}
