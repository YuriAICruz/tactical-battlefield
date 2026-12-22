// Phase 12 of docs/features/37: saving and loading the battlefield.
#include "Tests/SpatialTestsHelper.h"
#include "Spatial/BattlefieldCodec.h"
#include "Core/ByteStream.h"

namespace
{
	// One of everything.
	FBattlefield Full()
	{
		FBattlefield field = Field(10, 10);
		FTerrainType mud = Terrain(1, 2);
		mud.name = "mud";
		mud.cover = ECover::Half;
		field.DefineTerrain(mud);
		field.SetTerrain({0, 0, 9}, 1);

		FLayerConfig roof;
		roof.name = "roof";
		roof.baseHeight = 3.0f;
		roof.surface = {{9, 9}, {8, 9}};
		field.AddLayer(roof);
		field.AddLink({{0, 7, 9}, {1, 8, 9}, 2.0f, true});

		field.AddBuilding({1, {{2, 2}, {3, 2}}, 2});
		FWallRun wall;
		wall.id = 1;
		wall.segments = {{{0, 2, 2}, EDirection::North}, {{0, 3, 2}, EDirection::North}};
		field.AddWall(wall);
		field.SetEdge({0, 0, 0}, EDirection::West, EEdgeKind::DoorClosed);
		field.AddRamp({1, ERampKind::Stairs, {0, 2, 4}, {field.GetBuildingLayer(1, 1), 2, 2}, 70.0f});

		FUnitRecord big = Unit(1, 5, 5, ETeams::Player);
		big.footprint = {{0, 0}, {1, 0}};
		big.rotation = 1;
		field.RegisterUnit(big);
		field.Reserve(1, {{0, 6, 6}});
		FMoveRules rules;
		rules.adjacency = EAdjacency::Eight;
		rules.maxStepUp = 2.0f;
		field.SetMoveRules(1, rules);

		FEnvironmentObject rock;
		rock.id = 1;
		rock.kind = "rock";
		rock.origin = {0, 8, 1};
		rock.blocksMove = true;
		rock.cover = ECover::Full;
		field.AddObject(rock);

		FDeploymentZone zone;
		zone.id = 1;
		zone.teams = ETeams::Player;
		zone.cells = {{0, 8}, {1, 8}};
		field.AddZone(zone);
		FRestrictedArea area;
		area.id = 1;
		area.cells = {{9, 0}};
		area.blocksPosition = true;
		field.AddRestriction(area);
		return field;
	}
}

SPATIAL_TEST(Codec, B58_B59_EverythingRoundTrips)
{
	const FBattlefield field = Full();
	const std::vector<uint8> bytes = FBattlefieldCodec::Save(field);
	FBattlefield loaded;
	std::string error;
	TestTrue(TEXT("Loads"), FBattlefieldCodec::Load(bytes, loaded, &error));
	TestEqual(TEXT("No error"), error, std::string());
	TestTrue(TEXT("Same bytes again"), FBattlefieldCodec::Save(loaded) == bytes);
	TestEqual(TEXT("Layers"), loaded.GetLayerCount(), field.GetLayerCount());
	TestEqual(TEXT("Unit cell"), loaded.GetUnitAt({0, 5, 6}), 1u);
	TestEqual(TEXT("Reservation"), loaded.GetReservation({0, 6, 6}), 1u);
	TestEqual(TEXT("Object"), loaded.GetObjectsAt({0, 8, 1}).size(), size_t{1});
	TestTrue(TEXT("Restriction"), loaded.IsRestricted({0, 9, 0}, false));
	TestTrue(TEXT("Wall stays shut"), !loaded.SetEdge({0, 2, 2}, EDirection::North, EEdgeKind::Open));
	TestEqual(TEXT("Zones"), loaded.GetZonesAt({0, 0, 8}).size(), size_t{1});
	TestEqual(TEXT("Building"), loaded.GetBuildingLayer(1, 1), field.GetBuildingLayer(1, 1));
	TestEqual(TEXT("Terrain name"), loaded.FindTerrain(1)->name, std::string("mud"));
	TestTrue(TEXT("Consistent"), Consistent(loaded));
	FPathResult before;
	FPathResult after;
	const bool found = field.FindPath(1, {0, 1, 5}, before);
	TestTrue(TEXT("Navigation agrees"), loaded.FindPath(1, {0, 1, 5}, after) == found && after.cost == before.cost);
	TestTrue(TEXT("Carries on"), loaded.RemoveRamp(1) && loaded.MoveUnit(1, {0, 1, 5}));
	loaded.Reset();
	TestEqual(TEXT("Resets to the loaded state"), loaded.GetUnitAt({0, 5, 5}), 1u);
	return true;
}

SPATIAL_TEST(Codec, B59_DamagedSavesAreRefused)
{
	const std::vector<uint8> bytes = FBattlefieldCodec::Save(Full());
	FBattlefield out = Field(3, 3);
	std::string error;
	std::vector<uint8> bad = bytes;
	bad[bad.size() / 2] ^= 4;
	TestFalse(TEXT("Flipped bit"), FBattlefieldCodec::Load(bad, out, &error));
	TestFalse(TEXT("Says why"), error.empty());
	bad = bytes;
	bad.resize(bad.size() / 2);
	TestFalse(TEXT("Cut off"), FBattlefieldCodec::Load(bad, out));
	TestFalse(TEXT("Empty"), FBattlefieldCodec::Load({}, out));
	TestEqual(TEXT("Target untouched"), static_cast<int32>(out.GetWidth()), 3);
	return true;
}

SPATIAL_TEST(Codec, B59_HugeDimensionsAreRefused)
{
	// A wide, empty map with many layers: the bytes for them are not there.
	FByteWriter payload;
	payload.Put(uint16{65535});
	payload.Put(uint16{0});
	payload.PutCount(0); // terrain types
	payload.PutCount(1000);
	for (int32 i = 0; i < 4000; ++i)
	{
		payload.Put(int32{0});
	}
	FBattlefield out;
	std::string error;
	TestFalse(TEXT("Refused"), FBattlefieldCodec::Load(payload.Seal(0x31444642, 1), out, &error));
	TestEqual(TEXT("Before allocating"), error, std::string("truncated layers"));
	return true;
}

SPATIAL_TEST(Codec, B59_BadMoveRulesAreRefused)
{
	FBattlefield field = Field(3, 3);
	field.RegisterUnit(Unit(1, 0, 0));
	FMoveRules rules;
	rules.tileSize = 0.0f;
	TestFalse(TEXT("No tile size"), field.SetMoveRules(1, rules));
	rules.tileSize = 1.0f;
	rules.maxDrop = -1.0f;
	TestFalse(TEXT("Negative drop"), field.SetMoveRules(1, rules));
	rules.maxDrop = 1.0f;
	TestTrue(TEXT("Good ones"), field.SetMoveRules(1, rules));
	return true;
}

SPATIAL_TEST(Codec, B59_HostileValuesAreRefused)
{
	// Change single bytes and repair the checksum: loading must refuse or give a consistent battlefield.
	const std::vector<uint8> bytes = FBattlefieldCodec::Save(Full());
	int32 refused = 0;
	int32 inconsistent = 0;
	for (size_t at = 6; at + 8 < bytes.size(); at += 7)
	{
		std::vector<uint8> bad = bytes;
		bad[at] = static_cast<uint8>(bad[at] ^ 0xFF);
		const uint64 hash = HashBytes(bad.data(), bad.size() - 8);
		std::memcpy(bad.data() + bad.size() - 8, &hash, 8);
		FBattlefield out;
		if (FBattlefieldCodec::Load(bad, out))
		{
			std::vector<std::string> problems;
			inconsistent += out.Validate(problems) ? 0 : 1;
		}
		else
		{
			++refused;
		}
	}
	TestEqual(TEXT("Accepted ones hold together"), inconsistent, 0);
	TestTrue(TEXT("Some changes are refused"), refused > 0);
	return true;
}
