#pragma once
#include "Spatial/Battlefield.h"
#include <algorithm>
#include <set>
#include <tuple>

struct FBattlefield::FState
{
	struct FLayer
	{
		FGrid grid;
		std::vector<uint32> occupant; // unit id per cell, 0 = free
		FHeightMap heights;
		std::string name = "ground";
		ELayerKind kind = ELayerKind::Ground;
		float baseHeight = 0.0f;
		std::vector<bool> surface; // floor per cell
		std::map<size_t, std::vector<int32>> objectCells; // cell index -> object ids
		std::vector<uint8> closed; // restricted cells: kNoPosition, kNoDeployment (see IndexRestrictions)

		// The terrain id of a cell is its grid tag.
		FLayer(uint16 width, uint16 height) :
			grid(width, height),
			occupant(static_cast<size_t>(width) * height, 0),
			heights(width, height),
			surface(static_cast<size_t>(width) * height, true),
			closed(static_cast<size_t>(width) * height, 0)
		{
		}

		size_t Index(int32 x, int32 y) const { return static_cast<size_t>(y) * grid.GetWidth() + x; }
	};

	static constexpr uint8 kNoPosition = 1;
	static constexpr uint8 kNoDeployment = 2;

	std::vector<FLayer> layers;

	// The restrictions as one byte per cell, so asking about a cell does not scan every area. Rebuilt on change.
	void IndexRestrictions()
	{
		for (FLayer& layer : layers)
		{
			std::ranges::fill(layer.closed, uint8{0});
		}
		for (const auto& [id, area] : restrictions)
		{
			const uint8 bits = area.blocksPosition
				                   ? kNoPosition | kNoDeployment
				                   : (area.blocksDeployment ? kNoDeployment : 0);
			for (const FGrid::FGridCoordinate& cell : area.cells)
			{
				FLayer& layer = layers[area.layer];
				layer.closed[layer.Index(cell.x, cell.y)] |= bits;
			}
		}
	}

	// FGrid cannot be assigned, so a layer is replaced by building the new one in its place.
	void ReplaceLayer(size_t index, const FLayer& layer)
	{
		std::destroy_at(&layers[index]);
		std::construct_at(&layers[index], layer);
	}
	std::map<int32, FTerrainType> terrainTypes{{0, FTerrainType{}}};
	std::map<uint32, FUnitRecord> units;
	std::map<int32, FEnvironmentObject> objects;
	std::map<uint64, EEdgeKind> edges; // only the ones that are not Open
	std::vector<FLayerLink> links;

	// Where the links lead from each spot, so a search does not scan them all. Rebuilt when the links change.
	struct FExit
	{
		FSpot to;
		float cost;
	};

	std::map<std::tuple<int32, int32, int32>, std::vector<FExit>> exits;

	const std::vector<FExit>& ExitsFrom(const FSpot& spot) const
	{
		static const std::vector<FExit> kNone;
		const auto found = exits.find({spot.layer, spot.x, spot.y});
		return found == exits.end() ? kNone : found->second;
	}

	void IndexLinks()
	{
		exits.clear();
		for (const FLayerLink& link : links)
		{
			exits[{link.from.layer, link.from.x, link.from.y}].push_back({link.to, link.cost});
			if (!link.oneWay)
			{
				exits[{link.to.layer, link.to.x, link.to.y}].push_back({link.from, link.cost});
			}
		}
	}

	// The one slope test for placing and for terrain edits. Cells are 1 unit wide; the slack absorbs rounding.
	static bool IsTooSteep(const FHeightMap& heights, const FSpot& cell, float maxSlope)
	{
		return heights.GetCellSlope(cell.x, cell.y, 1.0f) > maxSlope + 1.0e-3f;
	}

	struct FBuilt
	{
		FBuilding record;
		std::vector<int32> layers; // storeys above the ground floor
	};

	// What a foundation did to a corner, so moving or removing it can put the old ground back.
	struct FGroundChange
	{
		int16 before = 0;
		int16 after = 0;
	};

	std::map<int32, std::map<std::pair<int32, int32>, FGroundChange>> ground; // by foundation id
	std::set<int32> freeLayers; // emptied by a demolition; AddLayer fills these first
	std::map<int32, FFoundation> foundations;
	std::map<int32, FRamp> ramps;
	std::map<int32, FBuilt> buildings;
	std::map<int32, FWallRun> walls;
	std::map<uint64, int32> wallSides; // edge key -> the wall that owns it
	std::map<std::tuple<int32, int32, int32>, uint32> reserved; // layer, x, y -> unit id
	std::map<uint32, FMoveRules> moveRules;
	std::map<int32, FDeploymentZone> zones;
	std::map<int32, FRestrictedArea> restrictions;
	EZoneOverlap zoneOverlap = EZoneOverlap::Allow;
};
