#pragma once
#include "Framework/AutomationShim.h"
#include "Spatial/Battlefield.h"
#include <algorithm>

// SPATIAL_TEST(Suite, Name) registers "Hellmarch.Spatial.Suite.Name". Names start with the requirement id (B01...).
#define SPATIAL_TEST(Suite, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpatial##Suite##Name, "Hellmarch.Spatial." #Suite "." #Name, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool FSpatial##Suite##Name::RunTest(const FString& Parameters)

namespace SpatialTestsHelper
{
inline FTerrainType Terrain(int32 id, int8 weight = 0, bool blocksSight = false)
{
	FTerrainType type;
	type.id = id;
	type.name = "terrain" + std::to_string(id);
	type.moveWeight = weight;
	type.blocksSight = blocksSight;
	return type;
}

inline FUnitRecord Unit(uint32 id, int32 x, int32 y, ETeams team = ETeams::Player, int32 layer = 0)
{
	FUnitRecord unit;
	unit.id = id;
	unit.team = team;
	unit.origin = {layer, x, y};
	return unit;
}

inline FBattlefield Field(int width = 10, int height = 10)
{
	const FGrid grid(static_cast<uint16_t>(width), static_cast<uint16_t>(height));
	return FBattlefield(grid);
}

inline bool Consistent(const FBattlefield& field)
{
	std::vector<std::string> problems;
	return field.Validate(problems);
}
}

using namespace SpatialTestsHelper;
