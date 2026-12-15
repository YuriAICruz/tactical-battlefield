#pragma once
#include "Platform/CoreTypes.h"
#include "Core/Grid.h"
#include "Core/Action.h"
#include "Enums/BattleAction.h"
#include "Enums/Teams.h"

class FBaseUnit;
class FBattlefieldData;
class FTeamSystem;

class BATTLEFIELD_API FBattleQueries
{
public:
	FBattleQueries(const FTeamSystem* teamSystem, const FGrid* grid, const FBattlefieldData* battlefield,
	               const std::vector<FActionDef>* actions = nullptr) :
		mTeamSystem(teamSystem),
		mpGrid(grid),
		mBattlefield(battlefield),
		mActions(actions)
	{
	}

	void GetMovementArea(const FBaseUnit* unit, std::vector<FGrid::FGridCoordinate>& neighbours,
	                     bool passThroughAllies = false) const;
	bool HasWinner() const;
	ETeams GetWinner() const;
	ETeams GetCurrentTeam() const;
	void GetUnitsForTeam(ETeams filterMask, std::vector<FBaseUnit*>& unitsList) const;
	void GetUnitsForCurrentTeam(std::vector<FBaseUnit*>& unitsList) const;
	// Living units of the team that have not waited this phase.
	void GetActableUnits(ETeams team, std::vector<FBaseUnit*>& unitsList) const;
	// True when the team has no living unit left that has not waited (also true for an empty team).
	bool AllUnitsWaited(ETeams team) const;
	FBaseUnit* GetUnitAt(FGrid::FGridCoordinate position) const;
	void GetAttackableTargets(const FBaseUnit* unit, std::vector<const FGridEntity*>& targets) const;
	// Units of the opposing team the unit could hit if it stood on `tile` with its equipped weapon.
	void GetAttackableTargetsFrom(const FBaseUnit* unit, FGrid::FGridCoordinate tile,
	                              std::vector<const FGridEntity*>& targets) const;
	// Tiles (inside the grid) with minRange <= distance <= maxRange from `fromTile` for the equipped weapon.
	// Empty when the unit has no weapon. Ignores units and blocked tiles (it is a threat/overlay area). With line of
	// fire on (FGrid::SetLineOfFireEnabled), tiles without line of fire from `fromTile` are left out.
	void GetAttackArea(const FBaseUnit* unit, FGrid::FGridCoordinate fromTile,
	                   std::vector<FGrid::FGridCoordinate>& area) const;
	// Where `shooter`, standing on `fromTile`, would shoot `targetTile` from with its equipped weapon
	// (FGrid::FindShot). False when unarmed or nothing reaches.
	bool FindShot(const FBaseUnit* shooter, FGrid::FGridCoordinate fromTile, FGrid::FGridCoordinate targetTile,
	              FGrid::FGridCoordinate& fireTile) const;
	// The shot back at `foe`: at its own tile, or else at a tile it leaned out to in order to shoot the shooter.
	// `hitTile` is where the foe is struck.
	bool FindReturnShot(const FBaseUnit* shooter, FGrid::FGridCoordinate fromTile, const FBaseUnit* foe,
	                    FGrid::FGridCoordinate foeTile, FGrid::FGridCoordinate& fireTile,
	                    FGrid::FGridCoordinate& hitTile) const;
	void GetVisibleUnits(const FBaseUnit* unit, std::vector<const FGridEntity*>& units, ETeams filterMask) const;
	bool HasLineOfSight(const FBaseUnit* unit, FGrid::FGridCoordinate target) const;
	void GetVisionRange(FGrid::FGridCoordinate origin, int range, std::vector<FGrid::FGridCoordinate>& vision,
	                    bool checkBlockedTiles) const;
	void GetNeighbours(FGrid::FGridCoordinate origin, int range,
	                   std::vector<FGrid::FGridCoordinate>& neighbours) const;
	void GetWeightedNeighbours(FGrid::FGridCoordinate origin, int range,
	                           std::vector<FGrid::FGridCoordinate>& neighbours, bool checkBlockedTiles) const;
	FBaseUnit* FindNearestUnit(const FBaseUnit* unit, int32 range) const;
	void GetPath(FGrid::FGridCoordinate origin, FGrid::FGridCoordinate destination, int32 size,
	             std::vector<FGrid::FGridCoordinate>& path) const;
	void GetPathTo(const FBaseUnit* unit, const FBaseUnit* target, int32 size,
	               std::vector<FGrid::FGridCoordinate>& path) const;
	int32 GetUnitMovementCost(const FBaseUnit* unit, FGrid::FGridCoordinate destination) const;
	static EBattleAction GetValidActions(const FBaseUnit* unit, int32 cost = 1);
	// Registered actions the living unit has the AP for and whose canUse (if any) returns true. Pointers stay
	// valid until the registry changes.
	void GetAvailableActions(const FBaseUnit* unit, std::vector<const FActionDef*>& actions) const;

private:
	const FTeamSystem* mTeamSystem;
	const FGrid* mpGrid;
	const FBattlefieldData* mBattlefield;
	const std::vector<FActionDef>* mActions;
};
