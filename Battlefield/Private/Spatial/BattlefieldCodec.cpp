#include "Spatial/BattlefieldCodec.h"
#include "Spatial/BattlefieldState.h"
#include "Core/ByteStream.h"
#include <algorithm>
#include <array>
#include <set>

namespace
{
	constexpr uint32 kMagic = 0x31444642; // "BFD1"
	constexpr uint16 kVersion = 1;
	constexpr size_t kMaxCells = 1u << 22; // across all layers
	constexpr uint8 kAllTeams = 7;

	using FCells = std::vector<FGrid::FGridCoordinate>;

	void Put(FByteWriter& out, const FSpot& spot)
	{
		out.Put(spot.layer);
		out.Put(spot.x);
		out.Put(spot.y);
	}

	FSpot Spot(FByteReader& in)
	{
		FSpot spot;
		spot.layer = in.Get<int32>();
		spot.x = in.Get<int32>();
		spot.y = in.Get<int32>();
		return spot;
	}

	void Put(FByteWriter& out, const FCells& cells)
	{
		out.PutCount(cells.size());
		for (const FGrid::FGridCoordinate& cell : cells)
		{
			out.Put(cell.x);
			out.Put(cell.y);
		}
	}

	FCells Cells(FByteReader& in)
	{
		FCells cells(in.Count(8));
		for (FGrid::FGridCoordinate& cell : cells)
		{
			cell.x = in.Get<int32>();
			cell.y = in.Get<int32>();
		}
		return cells;
	}

	ETeams Teams(FByteReader& in)
	{
		const uint8 teams = in.Get<uint8>();
		if (teams > kAllTeams)
		{
			in.Fail();
		}
		return static_cast<ETeams>(teams);
	}

	// Offsets far outside any map are refused before they are added up.
	bool IsNear(const FCells& cells)
	{
		return std::ranges::all_of(cells, [](const FGrid::FGridCoordinate& c)
		{
			return c.x >= -0xFFFF && c.x <= 0xFFFF && c.y >= -0xFFFF && c.y <= 0xFFFF;
		});
	}
}

std::vector<uint8> FBattlefieldCodec::Save(const FBattlefield& field)
{
	const FBattlefield::FState& state = *field.mState;
	FByteWriter out;
	out.Put(field.GetWidth());
	out.Put(field.GetHeight());

	out.PutCount(state.terrainTypes.size());
	for (const auto& [id, type] : state.terrainTypes)
	{
		out.Put(id);
		out.PutString(type.name);
		out.Put(type.moveWeight);
		out.Put(static_cast<uint8>(type.blocksSight));
		out.Put(type.concealment);
		out.Put(type.environment);
		out.Put(type.sightHeight);
		out.Put(type.cover);
	}

	out.PutCount(state.layers.size());
	for (const auto& layer : state.layers)
	{
		out.PutString(layer.name);
		out.Put(layer.kind);
		out.Put(layer.baseHeight);
		out.Put(layer.heights.GetStepSize());
		for (const int16 corner : layer.heights.GetCorners())
		{
			out.Put(corner);
		}
		for (int32 y = 0; y < field.GetHeight(); ++y)
		{
			for (int32 x = 0; x < field.GetWidth(); ++x)
			{
				const FGrid::FTileData* tile = layer.grid.TryGetTile(x, y);
				out.Put(tile->weight);
				out.Put(tile->tag);
				out.Put(static_cast<uint8>(layer.grid.BlocksSight(x, y)));
				out.Put(static_cast<uint8>(layer.surface[layer.Index(x, y)]));
			}
		}
	}

	out.PutCount(state.units.size());
	for (const auto& [id, unit] : state.units)
	{
		out.Put(id);
		out.Put(unit.team);
		Put(out, unit.origin);
		Put(out, unit.footprint);
		out.Put(unit.rotation);
		out.Put(unit.height);
	}

	out.PutCount(state.objects.size());
	for (const auto& [id, object] : state.objects)
	{
		out.Put(id);
		out.PutString(object.kind);
		Put(out, object.origin);
		Put(out, object.footprint);
		out.Put(object.rotation);
		out.Put(object.zOffset);
		out.Put(object.height);
		out.Put(static_cast<uint8>(object.blocksMove));
		out.Put(static_cast<uint8>(object.blocksSight));
		out.Put(object.extraCost);
		out.Put(object.cover);
		out.Put(object.maxSlope);
		out.Put(static_cast<uint8>(object.alignToSurface));
	}

	out.PutCount(state.edges.size());
	for (const auto& [key, kind] : state.edges)
	{
		out.Put(key);
		out.Put(kind);
	}

	out.PutCount(state.links.size());
	for (const FLayerLink& link : state.links)
	{
		Put(out, link.from);
		Put(out, link.to);
		out.Put(link.cost);
		out.Put(static_cast<uint8>(link.oneWay));
	}

	out.PutCount(state.reserved.size());
	for (const auto& [key, holder] : state.reserved)
	{
		Put(out, FSpot{std::get<0>(key), std::get<1>(key), std::get<2>(key)});
		out.Put(holder);
	}

	out.PutCount(state.moveRules.size());
	for (const auto& [id, rules] : state.moveRules)
	{
		out.Put(id);
		out.Put(rules.adjacency);
		out.Put(rules.maxStepUp);
		out.Put(rules.maxDrop);
		out.Put(rules.maxSlope);
		out.Put(rules.climbCost);
		out.Put(rules.tileSize);
	}

	out.Put(state.zoneOverlap);
	out.PutCount(state.zones.size());
	for (const auto& [id, zone] : state.zones)
	{
		out.Put(id);
		out.Put(zone.teams);
		out.Put(zone.layer);
		Put(out, zone.cells);
	}
	out.PutCount(state.restrictions.size());
	for (const auto& [id, area] : state.restrictions)
	{
		out.Put(id);
		out.Put(area.layer);
		Put(out, area.cells);
		out.Put(static_cast<uint8>(area.blocksDeployment));
		out.Put(static_cast<uint8>(area.blocksPosition));
	}

	out.PutCount(state.walls.size());
	for (const auto& [id, wall] : state.walls)
	{
		out.Put(id);
		out.PutCount(wall.segments.size());
		for (const FWallSegmentRef& segment : wall.segments)
		{
			Put(out, segment.spot);
			out.Put(segment.side);
		}
		out.Put(wall.height);
		out.Put(wall.top);
	}

	out.PutCount(state.foundations.size());
	for (const auto& [id, foundation] : state.foundations)
	{
		out.Put(id);
		out.Put(foundation.layer);
		Put(out, foundation.cells);
		out.Put(foundation.elevation);
		out.Put(foundation.terrain);
		out.Put(foundation.blend);
	}

	out.PutCount(state.ramps.size());
	for (const auto& [id, ramp] : state.ramps)
	{
		out.Put(id);
		out.Put(ramp.kind);
		Put(out, ramp.from);
		Put(out, ramp.to);
		out.Put(ramp.maxSlope);
		out.Put(ramp.maxStepHeight);
		out.Put(ramp.cost);
	}

	out.PutCount(state.buildings.size());
	for (const auto& [id, built] : state.buildings)
	{
		out.Put(id);
		Put(out, built.record.cells);
		out.Put(built.record.floors);
		out.Put(built.record.floorHeight);
		out.Put(built.record.maxGroundDifference);
		out.PutCount(built.layers.size());
		for (const int32 layer : built.layers)
		{
			out.Put(layer);
		}
	}
	out.PutCount(state.ground.size());
	for (const auto& [id, corners] : state.ground)
	{
		out.Put(id);
		out.PutCount(corners.size());
		for (const auto& [at, change] : corners)
		{
			out.Put(at.first);
			out.Put(at.second);
			out.Put(change.before);
			out.Put(change.after);
		}
	}
	out.PutCount(state.freeLayers.size());
	for (const int32 layer : state.freeLayers)
	{
		out.Put(layer);
	}
	return out.Seal(kMagic, kVersion);
}

bool FBattlefieldCodec::Load(const std::vector<uint8>& bytes, FBattlefield& out, std::string* error)
{
	const auto fail = [error](const std::string& message)
	{
		if (error)
		{
			*error = message;
		}
		return false;
	};

	FByteReader in(bytes, kMagic, kVersion);
	if (!in.Ok())
	{
		return fail("not a battlefield save, a different version, or damaged");
	}
	FBattlefield field;
	FBattlefield::FState& state = *field.mState;
	state.layers.clear();
	state.terrainTypes.clear();
	const uint16 width = in.Get<uint16>();
	const uint16 height = in.Get<uint16>();
	const size_t cells = static_cast<size_t>(width) * height;

	for (size_t i = in.Count(19); i > 0 && in.Ok(); --i)
	{
		FTerrainType type;
		type.id = in.Get<int32>();
		type.name = in.String();
		type.moveWeight = in.Get<int8>();
		type.blocksSight = in.Bool();
		type.concealment = in.Get<int32>();
		type.environment = in.Get<uint32>();
		type.sightHeight = in.Float();
		type.cover = in.Enum(ECover::Full);
		if (type.id < 0 || !state.terrainTypes.emplace(type.id, type).second)
		{
			return fail("bad terrain type");
		}
	}

	const size_t layerCount = in.Count(13);
	if (!in.Ok() || layerCount == 0 || cells > kMaxCells || layerCount > kMaxCells / std::max<size_t>(cells, 1))
	{
		return fail("bad dimensions");
	}
	// Each layer's bytes must really be there before anything of that size is allocated (a map with no cells still
	// has one row or column of corners).
	const size_t layerBytes = 13 + 2 * (static_cast<size_t>(width) + 1) * (static_cast<size_t>(height) + 1) + 7 * cells;
	if (layerCount > in.Remaining() / layerBytes)
	{
		return fail("truncated layers");
	}
	for (size_t index = 0; index < layerCount && in.Ok(); ++index)
	{
		auto& layer = state.layers.emplace_back(width, height);
		layer.name = in.String();
		layer.kind = in.Enum(ELayerKind::Rooftop);
		layer.baseHeight = in.Float();
		const float step = in.Float();
		std::vector<int16> corners(layer.heights.GetCorners().size());
		for (int16& corner : corners)
		{
			corner = in.Get<int16>();
		}
		if (!layer.heights.SetStepSize(step) || !layer.heights.SetCorners(corners))
		{
			return fail("bad height data");
		}
		for (int32 y = 0; y < height && in.Ok(); ++y)
		{
			for (int32 x = 0; x < width; ++x)
			{
				const int8 weight = in.Get<int8>();
				const int32 tag = in.Get<int32>();
				layer.grid.SetTile(x, y, weight, tag);
				layer.grid.SetTileBlocksSight(x, y, in.Bool());
				layer.surface[layer.Index(x, y)] = in.Bool();
			}
		}
	}
	if (!in.Ok())
	{
		return fail("truncated layers");
	}

	const auto areCells = [&](int32 layer, const FCells& list)
	{
		return std::ranges::all_of(list, [&](const FGrid::FGridCoordinate& c)
		{
			return field.IsValid({layer, c.x, c.y});
		});
	};

	for (size_t i = in.Count(33); i > 0 && in.Ok(); --i)
	{
		FUnitRecord unit;
		unit.id = in.Get<uint32>();
		unit.team = Teams(in);
		unit.origin = Spot(in);
		unit.footprint = Cells(in);
		unit.rotation = in.Get<int32>();
		unit.height = in.Float();
		if (!in.Ok() || unit.id == 0 || unit.footprint.empty() || unit.rotation < 0 || unit.rotation > 3 ||
			!(unit.height > 0.0f) || !field.IsValid(unit.origin) || !IsNear(unit.footprint) ||
			!state.units.emplace(unit.id, unit).second)
		{
			return fail("bad unit");
		}
		for (const FSpot& cell : FBattlefield::CellsOf(unit))
		{
			if (!field.HasSurface(cell) || field.GetUnitAt(cell) != 0)
			{
				return fail("unit " + std::to_string(unit.id) + " does not fit where it stands");
			}
			auto& layer = state.layers[cell.layer];
			layer.occupant[layer.Index(cell.x, cell.y)] = unit.id;
		}
	}

	for (size_t i = in.Count(40); i > 0 && in.Ok(); --i)
	{
		FEnvironmentObject object;
		object.id = in.Get<int32>();
		object.kind = in.String();
		object.origin = Spot(in);
		object.footprint = Cells(in);
		object.rotation = in.Get<int32>();
		object.zOffset = in.Float();
		object.height = in.Float();
		object.blocksMove = in.Bool();
		object.blocksSight = in.Bool();
		object.extraCost = in.Get<int8>();
		object.cover = in.Enum(ECover::Full);
		object.maxSlope = in.Float();
		object.alignToSurface = in.Bool();
		if (!in.Ok() || object.id <= 0 || object.footprint.empty() || object.rotation < 0 || object.rotation > 3 ||
			!(object.height > 0.0f) || !(object.maxSlope >= 0.0f) || object.extraCost < 0 || !field.IsValid(object.origin) ||
			!IsNear(object.footprint) || !state.objects.emplace(object.id, object).second)
		{
			return fail("bad object");
		}
		if (!std::ranges::all_of(FBattlefield::CellsOf(object),
		                         [&](const FSpot& cell) { return field.HasSurface(cell); }))
		{
			return fail("object " + std::to_string(object.id) + " is off the floor");
		}
		field.IndexObject(object, true);
	}

	for (size_t i = in.Count(9); i > 0 && in.Ok(); --i)
	{
		const uint64 key = in.Get<uint64>();
		const EEdgeKind kind = in.Enum(EEdgeKind::Low);
		// See EdgeKey: layer, then y + 1 and x + 1 of the cell that owns the side.
		const uint64 layer = key >> 40;
		const int32 y = static_cast<int32>((key >> 20) & 0xFFFFF) - 1;
		const int32 x = static_cast<int32>((key >> 1) & 0x7FFFF) - 1;
		if (kind == EEdgeKind::Open || layer >= layerCount || x < -1 || x >= width || y < -1 || y >= height ||
			!state.edges.emplace(key, kind).second)
		{
			return fail("bad edge");
		}
	}

	std::set<std::array<int32, 6>> ends; // a set, so a file full of links stays quick to check
	for (size_t i = in.Count(29); i > 0 && in.Ok(); --i)
	{
		FLayerLink link;
		link.from = Spot(in);
		link.to = Spot(in);
		link.cost = in.Float();
		link.oneWay = in.Bool();
		if (!field.HasSurface(link.from) || !field.HasSurface(link.to) || link.from == link.to ||
			!(link.cost > 0.0f) ||
			!ends.insert({link.from.layer, link.from.x, link.from.y, link.to.layer, link.to.x, link.to.y}).second)
		{
			return fail("bad link");
		}
		state.links.push_back(link);
	}
	state.IndexLinks();

	for (size_t i = in.Count(16); i > 0 && in.Ok(); --i)
	{
		const FSpot spot = Spot(in);
		const uint32 holder = in.Get<uint32>();
		const uint32 occupant = field.GetUnitAt(spot);
		if (!field.HasSurface(spot) || !state.units.contains(holder) || (occupant != 0 && occupant != holder) ||
			!state.reserved.emplace(std::tuple{spot.layer, spot.x, spot.y}, holder).second)
		{
			return fail("bad reservation");
		}
	}

	for (size_t i = in.Count(25); i > 0 && in.Ok(); --i)
	{
		const uint32 id = in.Get<uint32>();
		FMoveRules rules;
		rules.adjacency = in.Enum(EAdjacency::Eight);
		rules.maxStepUp = in.Float();
		rules.maxDrop = in.Float();
		rules.maxSlope = in.Float();
		rules.climbCost = in.Float();
		rules.tileSize = in.Float();
		if (!state.units.contains(id) || !FBattlefield::AreSane(rules) || !state.moveRules.emplace(id, rules).second)
		{
			return fail("movement rules of an unknown unit");
		}
	}

	state.zoneOverlap = in.Enum(EZoneOverlap::Reject);
	for (size_t i = in.Count(13); i > 0 && in.Ok(); --i)
	{
		FDeploymentZone zone;
		zone.id = in.Get<int32>();
		zone.teams = Teams(in);
		zone.layer = in.Get<int32>();
		zone.cells = Cells(in);
		if (zone.id <= 0 || zone.cells.empty() || !areCells(zone.layer, zone.cells) ||
			!state.zones.emplace(zone.id, zone).second)
		{
			return fail("bad deployment zone");
		}
	}
	for (size_t i = in.Count(14); i > 0 && in.Ok(); --i)
	{
		FRestrictedArea area;
		area.id = in.Get<int32>();
		area.layer = in.Get<int32>();
		area.cells = Cells(in);
		area.blocksDeployment = in.Bool();
		area.blocksPosition = in.Bool();
		if (area.id <= 0 || area.cells.empty() || (!area.blocksDeployment && !area.blocksPosition) ||
			!areCells(area.layer, area.cells) ||
			!state.restrictions.emplace(area.id, area).second)
		{
			return fail("bad restricted area");
		}
	}
	state.IndexRestrictions();

	for (size_t i = in.Count(13); i > 0 && in.Ok(); --i)
	{
		FWallRun wall;
		wall.id = in.Get<int32>();
		wall.segments.resize(in.Count(13));
		for (FWallSegmentRef& segment : wall.segments)
		{
			segment.spot = Spot(in);
			segment.side = in.Enum(EDirection::North);
		}
		wall.height = in.Float();
		wall.top = in.Enum(EWallTop::Stepped);
		if (wall.id <= 0 || wall.segments.empty() || !(wall.height > 0.0f) || !state.walls.emplace(wall.id, wall).second)
		{
			return fail("bad wall");
		}
		for (const FWallSegmentRef& segment : wall.segments)
		{
			// The spot is checked first: a key of far-out coordinates would overflow.
			if (!field.IsValid(segment.spot) || segment.spot.layer != wall.segments.front().spot.layer ||
				!state.edges.contains(FBattlefield::EdgeKey(segment.spot, segment.side)) ||
				!state.wallSides.emplace(FBattlefield::EdgeKey(segment.spot, segment.side), wall.id).second)
			{
				return fail("wall " + std::to_string(wall.id) + " does not match the edges");
			}
		}
	}

	for (size_t i = in.Count(21); i > 0 && in.Ok(); --i)
	{
		FFoundation foundation;
		foundation.id = in.Get<int32>();
		foundation.layer = in.Get<int32>();
		foundation.cells = Cells(in);
		foundation.elevation = in.Float();
		foundation.terrain = in.Enum(EFoundationTerrain::LevelAndBlend);
		foundation.blend = in.Get<int32>();
		if (foundation.id <= 0 || foundation.cells.empty() || foundation.blend < 1 || foundation.blend > kMaxBlend ||
			!areCells(foundation.layer, foundation.cells) ||
			!state.foundations.emplace(foundation.id, foundation).second)
		{
			return fail("bad foundation");
		}
	}

	for (size_t i = in.Count(41); i > 0 && in.Ok(); --i)
	{
		FRamp ramp;
		ramp.id = in.Get<int32>();
		ramp.kind = in.Enum(ERampKind::Stairs);
		ramp.from = Spot(in);
		ramp.to = Spot(in);
		ramp.maxSlope = in.Float();
		ramp.maxStepHeight = in.Float();
		ramp.cost = in.Float();
		// Its link is not required: it may have been removed by hand. Later terrain edits may have changed its rise,
		// so only the record and its floor are checked.
		const ERampResult check = field.CheckRamp(ramp);
		if (check == ERampResult::BadRecord || check == ERampResult::NoFloor ||
			!state.ramps.emplace(ramp.id, ramp).second)
		{
			return fail("bad ramp");
		}
	}

	std::set<int32> storeys;
	for (size_t i = in.Count(24); i > 0 && in.Ok(); --i)
	{
		FBattlefield::FState::FBuilt built;
		built.record.id = in.Get<int32>();
		built.record.cells = Cells(in);
		built.record.floors = in.Get<int32>();
		built.record.floorHeight = in.Float();
		built.record.maxGroundDifference = in.Float();
		built.layers.resize(in.Count(4));
		for (int32& layer : built.layers)
		{
			layer = in.Get<int32>();
			if (layer <= 0 || layer >= static_cast<int32>(layerCount) || !storeys.insert(layer).second)
			{
				return fail("building floor without a layer of its own");
			}
		}
		const int32 id = built.record.id;
		if (!state.foundations.contains(id) || built.record.floors != static_cast<int32>(built.layers.size()) + 1 ||
			built.record.floors > kMaxFloors || !(built.record.floorHeight > 0.0f) ||
			!(built.record.maxGroundDifference >= 0.0f) || built.record.cells.empty() ||
			!areCells(0, built.record.cells) || !state.buildings.emplace(id, built).second)
		{
			return fail("bad building");
		}
	}

	for (size_t i = in.Count(8); i > 0 && in.Ok(); --i)
	{
		const int32 id = in.Get<int32>();
		const auto foundation = state.foundations.find(id);
		if (foundation == state.foundations.end() || state.ground.contains(id))
		{
			return fail("remembered ground without a foundation");
		}
		const FHeightMap& heights = state.layers[foundation->second.layer].heights;
		auto& corners = state.ground[id];
		for (size_t n = in.Count(12); n > 0 && in.Ok(); --n)
		{
			const int32 x = in.Get<int32>();
			const int32 y = in.Get<int32>();
			const int16 before = in.Get<int16>();
			const int16 after = in.Get<int16>();
			if (!heights.IsCorner(x, y) || !corners.emplace(std::pair{x, y}, FBattlefield::FState::FGroundChange{before, after}).second)
			{
				return fail("bad remembered ground");
			}
		}
	}
	for (size_t i = in.Count(4); i > 0 && in.Ok(); --i)
	{
		const int32 layer = in.Get<int32>();
		if (layer <= 0 || layer >= static_cast<int32>(layerCount) || storeys.contains(layer) ||
			std::ranges::find(state.layers[layer].surface, true) != state.layers[layer].surface.end() ||
			!state.freeLayers.insert(layer).second)
		{
			return fail("bad free layer");
		}
	}

	if (!in.AtEnd())
	{
		return fail("truncated or oversized data");
	}

	// Nothing solid may share its space; this needs every unit and object in place.
	for (const auto& [id, unit] : state.units)
	{
		for (const FSpot& cell : FBattlefield::CellsOf(unit))
		{
			if (field.IsRestricted(cell, false))
			{
				return fail("unit " + std::to_string(id) + " is in a closed area");
			}
			if (field.Collides(cell, 0.0f, unit.height, id))
			{
				return fail("unit " + std::to_string(id) + " is inside an object");
			}
		}
	}
	for (const auto& [id, object] : state.objects)
	{
		for (const FSpot& cell : FBattlefield::CellsOf(object))
		{
			if (object.blocksMove && field.Collides(cell, object.zOffset, object.zOffset + object.height, 0, id))
			{
				return fail("object " + std::to_string(id) + " overlaps something solid");
			}
		}
	}
	std::vector<std::string> problems;
	if (!field.Validate(problems))
	{
		return fail(problems.front());
	}

	field.MarkInitialState();
	out = field;
	return true;
}
