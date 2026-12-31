#include "Core/TerrainCodec.h"
#include "Core/ByteStream.h"

namespace
{
	constexpr uint32 kHeightMagic = 0x31544748; // "HGT1"
	constexpr uint32 kLandMagic = 0x31444E4C; // "LND1"
	constexpr uint32 kHistoryMagic = 0x31534948; // "HIS1"
	constexpr uint16 kVersion = 1;
	constexpr size_t kMaxCells = 4u * 1024u * 1024u;

	void Put(FByteWriter& out, const FHeightMap& map)
	{
		out.Put(map.GetWidth());
		out.Put(map.GetHeight());
		out.Put(map.GetStepSize());
		for (const int16 corner : map.GetCorners())
		{
			out.Put(corner);
		}
	}

	bool Read(FByteReader& in, FHeightMap& map)
	{
		const uint16 width = in.Get<uint16>();
		const uint16 height = in.Get<uint16>();
		const float step = in.Float();
		if (!in.Ok() || static_cast<size_t>(width) * height > kMaxCells)
		{
			return false;
		}
		FHeightMap loaded(width, height);
		std::vector<int16> corners(loaded.GetCorners().size());
		for (int16& corner : corners)
		{
			corner = in.Get<int16>();
		}
		if (!in.Ok() || !loaded.SetStepSize(step) || !loaded.SetCorners(corners))
		{
			return false;
		}
		map = loaded;
		return true;
	}
}

std::vector<uint8> FTerrainCodec::Save(const FHeightMap& map)
{
	FByteWriter out;
	Put(out, map);
	return out.Seal(kHeightMagic, kVersion);
}

bool FTerrainCodec::Load(const std::vector<uint8>& bytes, FHeightMap& out)
{
	FByteReader in(bytes, kHeightMagic, kVersion);
	FHeightMap map;
	if (!in.Ok() || !Read(in, map) || !in.AtEnd())
	{
		return false;
	}
	out = map;
	return true;
}

std::vector<uint8> FTerrainCodec::Save(const FLandscape& land)
{
	FByteWriter out;
	Put(out, land.GetBase());
	out.Put(land.GetCombine());
	out.PutCount(land.GetLandforms().size());
	for (const FLandform& form : land.GetLandforms())
	{
		out.Put(form.id);
		out.Put(form.shape);
		out.Put(form.profile);
		for (const float value : {form.x, form.y, form.radiusX, form.radiusY, form.rotation, form.height,
		                          form.plateau, form.peakX, form.peakY, form.stampHeight})
		{
			out.Put(value);
		}
		out.PutCount(form.points.size());
		for (const FLandformPoint& point : form.points)
		{
			out.Put(point.x);
			out.Put(point.y);
		}
		out.PutCount(form.stamp.size());
		for (const FStampCorner& corner : form.stamp)
		{
			out.Put(corner.x);
			out.Put(corner.y);
			out.Put(corner.steps);
		}
	}
	return out.Seal(kLandMagic, kVersion);
}

bool FTerrainCodec::Load(const std::vector<uint8>& bytes, FLandscape& out)
{
	FByteReader in(bytes, kLandMagic, kVersion);
	FHeightMap base;
	if (!in.Ok() || !Read(in, base))
	{
		return false;
	}
	FLandscape land(base);
	land.SetCombine(in.Enum(ELandformCombine::Latest));
	const size_t count = in.Count(46);
	for (size_t i = 0; i < count && in.Ok(); ++i)
	{
		FLandform form;
		form.id = in.Get<int32>();
		form.shape = in.Enum(ELandformShape::Stamp);
		form.profile = in.Enum(ELandformProfile::Cliff);
		for (float* value : {&form.x, &form.y, &form.radiusX, &form.radiusY, &form.rotation, &form.height,
		                     &form.plateau, &form.peakX, &form.peakY, &form.stampHeight})
		{
			*value = in.Float();
		}
		form.points.resize(in.Count(8));
		for (FLandformPoint& point : form.points)
		{
			point.x = in.Float();
			point.y = in.Float();
		}
		form.stamp.resize(in.Count(12));
		for (FStampCorner& corner : form.stamp)
		{
			corner.x = in.Get<int32>();
			corner.y = in.Get<int32>();
			corner.steps = in.Float();
		}
		if (!in.Ok() || !land.Add(form))
		{
			return false;
		}
	}
	if (!in.AtEnd())
	{
		return false;
	}
	out = land;
	return true;
}

std::vector<uint8> FTerrainCodec::Save(const FTerrainHistory& history)
{
	FByteWriter out;
	for (const auto* stack : {&history.mUndo, &history.mRedo})
	{
		out.PutCount(stack->size());
		for (const std::vector<FCornerChange>& step : *stack)
		{
			out.PutCount(step.size());
			for (const FCornerChange& change : step)
			{
				out.Put(change.x);
				out.Put(change.y);
				out.Put(change.before);
				out.Put(change.after);
			}
		}
	}
	return out.Seal(kHistoryMagic, kVersion);
}

bool FTerrainCodec::Load(const std::vector<uint8>& bytes, FTerrainHistory& out)
{
	FByteReader in(bytes, kHistoryMagic, kVersion);
	FTerrainHistory history;
	for (auto* stack : {&history.mUndo, &history.mRedo})
	{
		stack->resize(in.Count(4));
		if (stack->size() > static_cast<size_t>(FTerrainHistory::kMaxSteps))
		{
			return false;
		}
		for (std::vector<FCornerChange>& step : *stack)
		{
			step.resize(in.Count(12));
			for (FCornerChange& change : step)
			{
				change.x = in.Get<int32>();
				change.y = in.Get<int32>();
				change.before = in.Get<int16>();
				change.after = in.Get<int16>();
			}
		}
	}
	if (!in.AtEnd())
	{
		return false;
	}
	out = history;
	return true;
}
