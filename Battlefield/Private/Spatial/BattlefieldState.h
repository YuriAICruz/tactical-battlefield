#pragma once
#include "Spatial/Battlefield.h"

struct FBattlefield::FState
{
	struct FLayer
	{
		FGrid grid;
		std::vector<uint32> occupant; // unit id per cell, 0 = free
		FHeightMap heights;
		std::map<size_t, std::vector<int32>> objectCells; // cell index -> object ids

		// The terrain id of a cell is its grid tag.
		FLayer(uint16 width, uint16 height) :
			grid(width, height),
			occupant(static_cast<size_t>(width) * height, 0),
			heights(width, height)
		{
		}

		size_t Index(int32 x, int32 y) const { return static_cast<size_t>(y) * grid.GetWidth() + x; }
	};

	std::vector<FLayer> layers;
	std::map<int32, FTerrainType> terrainTypes{{0, FTerrainType{}}};
	std::map<uint32, FUnitRecord> units;
	std::map<int32, FEnvironmentObject> objects;
	std::map<uint64, EEdgeKind> edges; // only the ones that are not Open

	std::map<uint32, FMoveRules> moveRules;
	std::map<int32, FDeploymentZone> zones;
	std::map<int32, FRestrictedArea> restrictions;
	EZoneOverlap zoneOverlap = EZoneOverlap::Allow;
};
