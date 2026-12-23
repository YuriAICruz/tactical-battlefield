#pragma once
#include "Spatial/Battlefield.h"

// Binary save and load of a whole battlefield: layers, terrain, heights, units, objects, edges, links,
// reservations, movement rules, zones, restrictions, walls, foundations, ramps and buildings. Listeners and the
// Reset() state are not saved: a loaded battlefield resets to what was loaded. Saving equal states gives equal bytes.
class BATTLEFIELD_API FBattlefieldCodec
{
public:
	static std::vector<uint8> Save(const FBattlefield& field);
	// Refuses damaged bytes and states whose references or positions do not hold together. `out` is unchanged on
	// failure.
	static bool Load(const std::vector<uint8>& bytes, FBattlefield& out, std::string* error = nullptr);
};
