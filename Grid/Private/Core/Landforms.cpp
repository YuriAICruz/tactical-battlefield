#include "Core/Landforms.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <span>

namespace
{
	constexpr float kLimit = 65535.0f;

	bool IsBounded(float value)
	{
		return std::fabs(value) <= kLimit; // also refuses NaN
	}

	bool Inside(const std::vector<FLandformPoint>& polygon, float x, float y)
	{
		bool inside = false;
		for (size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++)
		{
			const FLandformPoint& a = polygon[i];
			const FLandformPoint& b = polygon[j];
			if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
			{
				inside = !inside;
			}
		}
		return inside;
	}

	// 0 at the peak, 1 on the outline: the share of the way from the peak through (x, y) to the outline.
	double Reach(const FLandform& form, double x, double y)
	{
		const double px = form.peakX;
		const double py = form.peakY;
		const double dx = x - px;
		const double dy = y - py;
		if (std::fabs(dx) < 1.0e-9 && std::fabs(dy) < 1.0e-9)
		{
			return 0.0;
		}
		if (form.shape == ELandformShape::Ellipse)
		{
			const double ax = dx / form.radiusX;
			const double ay = dy / form.radiusY;
			const double bx = px / form.radiusX;
			const double by = py / form.radiusY;
			const double a = ax * ax + ay * ay;
			const double b = 2.0 * (ax * bx + ay * by);
			const double c = bx * bx + by * by - 1.0; // < 0: the peak is inside
			const double s = (-b + std::sqrt(b * b - 4.0 * a * c)) / (2.0 * a);
			return 1.0 / s;
		}
		// A polygon brings its outline; a rectangle's four corners are built in place (no allocation per corner).
		const float rx = form.radiusX;
		const float ry = form.radiusY;
		const std::array<FLandformPoint, 4> box{{{-rx, -ry}, {rx, -ry}, {rx, ry}, {-rx, ry}}};
		const std::span<const FLandformPoint> outline = form.shape == ELandformShape::Polygon
			                                                ? std::span<const FLandformPoint>(form.points)
			                                                : std::span<const FLandformPoint>(box);
		double nearest = -1.0;
		for (size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
		{
			const double ex = outline[i].x - outline[j].x;
			const double ey = outline[i].y - outline[j].y;
			const double cross = dx * ey - dy * ex;
			if (std::fabs(cross) < 1.0e-12)
			{
				continue;
			}
			const double qx = outline[j].x - px;
			const double qy = outline[j].y - py;
			const double s = (qx * ey - qy * ex) / cross; // along the ray
			const double u = (qx * dy - qy * dx) / cross; // along the edge
			if (s > 0.0 && u >= -1.0e-9 && u <= 1.0 + 1.0e-9 && (nearest < 0.0 || s < nearest))
			{
				nearest = s;
			}
		}
		return nearest < 0.0 ? 2.0 : 1.0 / nearest;
	}

	double LineDistance(const std::vector<FLandformPoint>& line, double x, double y)
	{
		double best = -1.0;
		for (size_t i = 1; i < line.size(); ++i)
		{
			const double dx = line[i].x - line[i - 1].x;
			const double dy = line[i].y - line[i - 1].y;
			const double length = dx * dx + dy * dy;
			const double t = length > 0.0
				                 ? std::clamp(((x - line[i - 1].x) * dx + (y - line[i - 1].y) * dy) / length, 0.0, 1.0)
				                 : 0.0;
			const double distance = std::hypot(x - (line[i - 1].x + dx * t), y - (line[i - 1].y + dy * t));
			if (best < 0.0 || distance < best)
			{
				best = distance;
			}
		}
		return best;
	}

	double Fall(const FLandform& form, double reach)
	{
		if (reach >= 1.0 - 1.0e-9)
		{
			return 0.0;
		}
		const double u = std::max(0.0, (reach - form.plateau) / (1.0 - form.plateau));
		switch (form.profile)
		{
		case ELandformProfile::Smooth:
			return 1.0 - u * u * (3.0 - 2.0 * u);
		case ELandformProfile::Dome:
			return std::sqrt(1.0 - u * u);
		case ELandformProfile::Cliff:
			return 1.0;
		default:
			return 1.0 - u;
		}
	}
}

FLandscape::FLandscape(const FHeightMap& base) :
	mBase(base)
{
}

const FLandform* FLandscape::Find(int32 id) const
{
	const auto found = std::ranges::find(mForms, id, &FLandform::id);
	return found == mForms.end() ? nullptr : &*found;
}

bool FLandscape::IsValid(const FLandform& form)
{
	if (form.id <= 0 || !IsBounded(form.x) || !IsBounded(form.y) || !IsBounded(form.rotation) ||
		!IsBounded(form.height) || !(form.plateau >= 0.0f && form.plateau < 1.0f) ||
		std::ranges::any_of(form.points, [](const FLandformPoint& p) { return !IsBounded(p.x) || !IsBounded(p.y); }))
	{
		return false;
	}
	const auto isRadius = [](float radius) { return radius > 0.0f && radius <= kLimit; };
	switch (form.shape)
	{
	case ELandformShape::Ellipse:
		return isRadius(form.radiusX) && isRadius(form.radiusY) &&
			std::hypot(form.peakX / form.radiusX, form.peakY / form.radiusY) < 1.0f;
	case ELandformShape::Rectangle:
		return isRadius(form.radiusX) && isRadius(form.radiusY) && std::fabs(form.peakX) < form.radiusX &&
			std::fabs(form.peakY) < form.radiusY;
	case ELandformShape::Polygon:
		return form.points.size() >= 3 && IsBounded(form.peakX) && IsBounded(form.peakY) &&
			Inside(form.points, form.peakX, form.peakY);
	case ELandformShape::Ridge:
		return form.points.size() >= 2 && isRadius(form.radiusX);
	case ELandformShape::Stamp:
		// Fixed values only turn cleanly by quarter turns.
		return !form.stamp.empty() && IsBounded(form.stampHeight) &&
			// A tiny height would make the scale factor overflow.
			(form.stampHeight == 0.0f || std::fabs(form.stampHeight) >= 1.0e-3f) &&
			std::fmod(form.rotation, 90.0f) == 0.0f &&
			std::ranges::all_of(form.stamp, [](const FStampCorner& c) { return IsBounded(c.steps); });
	}
	return false;
}

bool FLandscape::Add(const FLandform& form)
{
	if (!IsValid(form) || Find(form.id) != nullptr)
	{
		return false;
	}
	mForms.push_back(form);
	return true;
}

bool FLandscape::Update(const FLandform& form)
{
	const auto found = std::ranges::find(mForms, form.id, &FLandform::id);
	if (found == mForms.end() || !IsValid(form))
	{
		return false;
	}
	*found = form;
	return true;
}

bool FLandscape::MoveTo(int32 id, float x, float y)
{
	const FLandform* form = Find(id);
	if (form == nullptr)
	{
		return false;
	}
	FLandform moved = *form;
	moved.x = x;
	moved.y = y;
	return Update(moved);
}

bool FLandscape::Rotate(int32 id, float degrees)
{
	const FLandform* form = Find(id);
	if (form == nullptr)
	{
		return false;
	}
	FLandform turned = *form;
	turned.rotation = degrees;
	return Update(turned);
}

bool FLandscape::Remove(int32 id)
{
	return std::erase_if(mForms, [id](const FLandform& form) { return form.id == id; }) != 0;
}

float FLandscape::Evaluate(const FLandform& form, int32 cornerX, int32 cornerY)
{
	if ((form.shape == ELandformShape::Ridge && form.points.size() < 2) ||
		(form.shape == ELandformShape::Polygon && form.points.size() < 3))
	{
		return 0.0f;
	}
	// Into the landform's own frame.
	const double radians = form.rotation * 3.14159265358979323846 / 180.0;
	const double cosine = std::cos(radians);
	const double sine = std::sin(radians);
	const double dx = cornerX - static_cast<double>(form.x);
	const double dy = cornerY - static_cast<double>(form.y);
	const double x = dx * cosine + dy * sine;
	const double y = dy * cosine - dx * sine;

	if (form.shape == ELandformShape::Stamp)
	{
		if (form.stampHeight == 0.0f)
		{
			return 0.0f;
		}
		const long long sx = std::llround(x);
		const long long sy = std::llround(y);
		const auto found = std::ranges::find_if(form.stamp, [&](const FStampCorner& c)
		{
			return c.x == sx && c.y == sy;
		});
		return found == form.stamp.end() ? 0.0f : found->steps * (form.height / form.stampHeight);
	}
	const double reach = form.shape == ELandformShape::Ridge
		                     ? LineDistance(form.points, x, y) / form.radiusX
		                     : Reach(form, x, y);
	return static_cast<float>(form.height * Fall(form, reach));
}

float FLandscape::Combined(const std::vector<const FLandform*>& forms, int32 x, int32 y) const
{
	float total = 0.0f;
	for (const FLandform* form : forms)
	{
		Apply(total, Evaluate(*form, x, y));
	}
	return total;
}

void FLandscape::Apply(float& total, float value) const
{
	if (mCombine == ELandformCombine::Add)
	{
		total += value;
	}
	else if (mCombine == ELandformCombine::Strongest ? std::fabs(value) > std::fabs(total) : value != 0.0f)
	{
		total = value;
	}
}

void FLandscape::Bounds(const FLandform& form, int32& x0, int32& y0, int32& x1, int32& y1)
{
	// The box in the landform's own frame, outside of which it gives 0.
	double left = -form.radiusX;
	double right = form.radiusX;
	double top = -form.radiusY;
	double bottom = form.radiusY;
	const auto cover = [&](double x, double y)
	{
		left = std::min(left, x);
		right = std::max(right, x);
		top = std::min(top, y);
		bottom = std::max(bottom, y);
	};
	if (form.shape == ELandformShape::Polygon || form.shape == ELandformShape::Ridge ||
		form.shape == ELandformShape::Stamp)
	{
		left = top = 1.0e30;
		right = bottom = -1.0e30;
		const double pad = form.shape == ELandformShape::Ridge ? form.radiusX : 0.0;
		for (const FLandformPoint& point : form.points)
		{
			cover(point.x - pad, point.y - pad);
			cover(point.x + pad, point.y + pad);
		}
		if (form.shape == ELandformShape::Stamp)
		{
			for (const FStampCorner& corner : form.stamp)
			{
				cover(corner.x, corner.y);
			}
		}
	}
	// Turned into the map, with one corner of slack for rounding.
	const double radians = form.rotation * 3.14159265358979323846 / 180.0;
	const double cosine = std::cos(radians);
	const double sine = std::sin(radians);
	double lowX = 1.0e30;
	double lowY = 1.0e30;
	double highX = -1.0e30;
	double highY = -1.0e30;
	for (const double x : {left, right})
	{
		for (const double y : {top, bottom})
		{
			const double mapX = form.x + x * cosine - y * sine;
			const double mapY = form.y + x * sine + y * cosine;
			lowX = std::min(lowX, mapX);
			highX = std::max(highX, mapX);
			lowY = std::min(lowY, mapY);
			highY = std::max(highY, mapY);
		}
	}
	const auto clamped = [](double value) { return static_cast<int32>(std::clamp(value, -1.0e9, 1.0e9)); };
	x0 = clamped(std::floor(lowX) - 1.0);
	y0 = clamped(std::floor(lowY) - 1.0);
	x1 = clamped(std::ceil(highX) + 1.0);
	y1 = clamped(std::ceil(highY) + 1.0);
}

std::vector<FStampCorner> FLandscape::Stamp(const std::vector<const FLandform*>& forms, int32 originX,
                                            int32 originY) const
{
	std::vector<FStampCorner> stamp;
	for (int32 y = 0; y <= mBase.GetHeight(); ++y)
	{
		for (int32 x = 0; x <= mBase.GetWidth(); ++x)
		{
			const float value = Combined(forms, x, y);
			if (value != 0.0f)
			{
				stamp.push_back({x - originX, y - originY, value});
			}
		}
	}
	return stamp;
}

namespace
{
	// A stamp is placed at its top (the value furthest from flat), so it moves and turns about that point.
	FLandform MakeStamp(int32 id, std::vector<FStampCorner> corners)
	{
		FLandform form;
		form.id = id;
		form.shape = ELandformShape::Stamp;
		const FStampCorner top = *std::ranges::max_element(corners, {}, [](const FStampCorner& corner)
		{
			return std::fabs(corner.steps);
		});
		form.x = static_cast<float>(top.x);
		form.y = static_cast<float>(top.y);
		const float peak = top.steps;
		for (FStampCorner& corner : corners)
		{
			corner.x -= top.x;
			corner.y -= top.y;
		}
		form.height = peak;
		form.stampHeight = peak;
		form.stamp = std::move(corners);
		return form;
	}
}

bool FLandscape::Merge(const std::vector<int32>& ids, int32 newId)
{
	const std::set<int32> wanted(ids.begin(), ids.end());
	if (wanted.size() < 2 || newId <= 0 || (Find(newId) != nullptr && !wanted.contains(newId)) ||
		std::ranges::any_of(wanted, [this](int32 id) { return Find(id) == nullptr; }))
	{
		return false;
	}
	std::vector<const FLandform*> forms;
	size_t place = mForms.size();
	for (size_t i = 0; i < mForms.size(); ++i)
	{
		if (wanted.contains(mForms[i].id))
		{
			forms.push_back(&mForms[i]);
			place = std::min(place, i);
		}
	}
	// Under Latest the order counts: something lying between the merged ones would end up above all of them.
	if (mCombine == ELandformCombine::Latest)
	{
		size_t last = place;
		for (size_t i = 0; i < mForms.size(); ++i)
		{
			last = wanted.contains(mForms[i].id) ? i : last;
		}
		if (last - place + 1 != wanted.size())
		{
			return false;
		}
	}
	std::vector<FStampCorner> corners = Stamp(forms, 0, 0);
	if (corners.empty())
	{
		return false;
	}
	const FLandform merged = MakeStamp(newId, std::move(corners));
	std::erase_if(mForms, [&](const FLandform& form) { return wanted.contains(form.id); });
	mForms.insert(mForms.begin() + static_cast<std::ptrdiff_t>(place), merged);
	return true;
}

bool FLandscape::Split(int32 id, const std::vector<FCoord>& cells, int32 newId)
{
	const FLandform* form = Find(id);
	if (form == nullptr || newId <= 0 || Find(newId) != nullptr)
	{
		return false;
	}
	std::set<std::pair<int32, int32>> taken;
	for (const FCoord& corner : mBase.CornersOf(cells))
	{
		taken.emplace(corner.x, corner.y);
	}
	std::vector<FStampCorner> inside;
	std::vector<FStampCorner> outside;
	for (const FStampCorner& corner : Stamp({form}, 0, 0))
	{
		(taken.contains({corner.x, corner.y}) ? inside : outside).push_back(corner);
	}
	if (inside.empty() || outside.empty())
	{
		return false;
	}
	const size_t place = static_cast<size_t>(form - mForms.data());
	mForms[place] = MakeStamp(id, std::move(outside));
	mForms.insert(mForms.begin() + static_cast<std::ptrdiff_t>(place) + 1, MakeStamp(newId, std::move(inside)));
	return true;
}

FHeightMap FLandscape::Compose() const
{
	const int32 columns = mBase.GetWidth() + 1;
	std::vector<float> totals(static_cast<size_t>(columns) * (mBase.GetHeight() + 1), 0.0f);
	// Each landform only visits the corners it can reach, in the order added.
	for (const FLandform& form : mForms)
	{
		int32 x0 = 0;
		int32 y0 = 0;
		int32 x1 = -1;
		int32 y1 = -1;
		Bounds(form, x0, y0, x1, y1);
		for (int32 y = std::max(y0, 0); y <= std::min<int32>(y1, mBase.GetHeight()); ++y)
		{
			for (int32 x = std::max(x0, 0); x <= std::min<int32>(x1, mBase.GetWidth()); ++x)
			{
				Apply(totals[static_cast<size_t>(y) * columns + x], Evaluate(form, x, y));
			}
		}
	}
	FHeightMap map = mBase;
	for (int32 y = 0; y <= map.GetHeight(); ++y)
	{
		for (int32 x = 0; x <= map.GetWidth(); ++x)
		{
			const float sum = std::round(mBase.GetCorner(x, y) + totals[static_cast<size_t>(y) * columns + x]);
			// Opposite infinities would give NaN, which has no integer value.
			const float steps = std::isnan(sum) ? mBase.GetCorner(x, y) : std::clamp(sum, -32768.0f, 32767.0f);
			map.SetCorner(x, y, static_cast<int16>(steps));
		}
	}
	return map;
}
