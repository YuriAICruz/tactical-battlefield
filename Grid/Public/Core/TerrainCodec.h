#pragma once
#include "Core/Landforms.h"
#include "Core/TerrainEdit.h"
#include <vector>

// Binary save and load of terrain data. Loading leaves `out` unchanged and returns false for bytes that are not
// a complete, unchanged save of this version.
class GRID_API FTerrainCodec
{
public:
	static std::vector<uint8> Save(const FHeightMap& map);
	static bool Load(const std::vector<uint8>& bytes, FHeightMap& out);

	// Base map, combine rule and every landform.
	static std::vector<uint8> Save(const FLandscape& land);
	static bool Load(const std::vector<uint8>& bytes, FLandscape& out);

	// The committed edits, so undo and redo survive a reload.
	static std::vector<uint8> Save(const FTerrainHistory& history);
	static bool Load(const std::vector<uint8>& bytes, FTerrainHistory& out);
};
