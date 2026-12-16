#pragma once
#include "Platform/CoreTypes.h"
#include "BattleQueries.h"
#include "Core/Action.h"
#include "Core/BattlefieldData.h"
#include "Events/AttackResult.h"
#include "Events/BattleAttackEvent.h"
#include "Events/BattleDamageEvent.h"
#include "Events/BattleHealedEvent.h"
#include "Events/BattleMoveEvent.h"
#include "Events/FBattleHealEvent.h"

class FBattleStateCodec;

class BATTLEFIELD_API FBattleController
{
	friend class FBattleStateCodec;

public:
	struct BATTLEFIELD_API FUnitData
	{
		FName name;
		ETeams team;
		FBaseUnit::FCombatStats combatStats;
		FBaseUnit::FTurnResources turnResources;
		FBaseUnit::FCombatWeapon weapon;
		FGrid::FGridCoordinate position;
		std::map<FName, int32> attributes; // optional, copied onto the unit at spawn
		std::vector<FWeaponDef> weapons; // optional; when not empty it replaces `weapon` (index 0 is equipped)
	};

	struct BATTLEFIELD_API FBattleStartData
	{
		std::vector<FUnitData> units;
	};

	//Battle lifecycle
	std::function<void(const FBattleStartData&)> OnBattleStarted;
	std::function<void(ETeams)> OnBattleEnded;
	std::function<void(ETeams)> OnWinnerDeclared;
	//Turn cycle
	std::function<void(ETeams)> OnTurnStarted;
	std::function<void(ETeams)> OnTurnEnded;
	//Unit lifecycle
	std::function<void(FBaseUnit*, const FGrid::FGridCoordinate& position)> OnUnitSpawned;
	std::function<void(const FBattleMoveEvent&)> OnUnitMoved;
	std::function<void(const FBattleAttackEvent&)> OnUnitDidAttacked;
	std::function<void(const FBattleHealEvent&)> OnUnitDidHealed;
	// Fired by DoUnitAction and PerformAction (kept one-argument for old callers).
	std::function<void(const FBaseUnit*)> OnUnitActionPerformed;
	// Fired by PerformAction right after OnUnitActionPerformed, with the id of the registered action.
	std::function<void(const FBaseUnit*, const FName& actionId)> OnActionPerformed;
	std::function<void(const FBaseUnit*)> OnUnitWaited;
	std::function<void(const FBattleDamageEvent&)> OnUnitDamaged;
	std::function<void(const FBattleHealedEvent&)> OnUnitHealed;
	std::function<void(const FBaseUnit*)> OnUnitDied;
	// Fired by WithdrawUnit, after the unit left its tile.
	std::function<void(const FBaseUnit*)> OnUnitWithdrawn;
	std::function<void(const FBaseUnit*, uint8)> OnStatusAdded;
	std::function<void(const FBaseUnit*, uint8)> OnStatusRemoved;
	std::function<void(const FBaseUnit*, uint8)> OnStatusTriggered;

	// Attack resolve hook: lets the client decide damage, hit and crit of AttackUnitWithWeapon. When unset the
	// built-in distance/aim formula is used (always a hit).
	// RULE: the hook (and PreviewAttack) may only call read-only queries. It must not move, spawn, attack,
	// heal, wait or end turns on this controller (asserted in debug builds). It must be pure for previews:
	// no RNG is consumed by the DLL, so any randomness belongs to the client.
	std::function<FAttackResult(FBaseUnit& attacker, FBaseUnit& target, const FWeaponDef& weapon)> OnResolveAttack;

	// State history (Core/BattleHistory.h). OnRestoreStatusEffect rebuilds a client-defined status effect during a
	// restore when the unit has no effect object of that type to keep; it must return an effect built for `unit`
	// with that type (built-in FStatusEffect types never reach it). OnStateRestored fires once after a restore;
	// no per-unit event fires during one. Unit pointers the client holds may be invalid after it (units spawned
	// after the record are destroyed), so re-read them there.
	std::function<std::unique_ptr<FBaseStatusEffect>(FBaseUnit& unit, uint8 type, uint32 ticks)> OnRestoreStatusEffect;
	std::function<void(int32 turn, ETeams team)> OnStateRestored;

	FBattleController(FGrid* grid);

	FBaseUnit* SpawnUnit(ETeams team,
	                     const FBaseUnit::FCombatStats& stats,
	                     const FBaseUnit::FTurnResources& resources,
	                     const FBaseUnit::FCombatWeapon& weapon,
	                     FGrid::FGridCoordinate position,
	                     const FName& name = FName(),
	                     const std::map<FName, int32>& attributes = {},
	                     const std::vector<FWeaponDef>& weapons = {});
	bool MoveUnit(FBaseUnit* Unit, FGrid::FGridCoordinate Destination) const;
	bool MoveUnitRaw(FBaseUnit* unit, FGrid::FGridCoordinate destination, int32 cost) const;
	bool AttackUnitWithWeapon(FBaseUnit* attacker, FBaseUnit* target) const;
	// Forecast of AttackUnitWithWeapon: the result the hook (or the default formula) gives, nothing is applied
	// and no event fires. Does not check team, AP or range. Unarmed or null units give {0, hit=false}.
	FAttackResult PreviewAttack(FBaseUnit* attacker, FBaseUnit* target) const;
	bool AttackUnitRaw(FBaseUnit* healer, FBaseUnit* target, int32 range, int32 cost, int32 damage) const;
	// A shot that missed its target and hit another unit on the way (feature 35, occlusion): `victim` takes `damage`
	// whatever its team and the distance, `shooter` pays nothing and needs no turn. The usual events fire
	// (OnUnitDidAttacked with the shooter and the victim, OnUnitDamaged, OnUnitDied). False for a null unit, for the
	// shooter as its own victim and for a dead victim. Not callable from OnResolveAttack.
	bool StrayHit(FBaseUnit* shooter, FBaseUnit* victim, int32 damage) const;
	// A reaction shot (feature 36, overwatch): `shooter` attacks `target` with its equipped weapon outside its turn.
	// The same rules as AttackUnitWithWeapon (hostile units, the weapon's range band, line of fire, leaning out, the
	// OnResolveAttack hook, the same events) except that the shooter's team need not be the acting team and the shot
	// costs no action points. False for a null, dead or same unit, for a friend, for an unarmed shooter and for a
	// target out of reach. There is no counter-attack: the client calls this and decides what follows. Not callable
	// from OnResolveAttack; callable from an event handler (OnUnitMoved: the unit that just moved is the target).
	bool ReactionAttack(FBaseUnit* shooter, FBaseUnit* target) const;
	bool HealUnitRaw(FBaseUnit* attacker, FBaseUnit* target, int32 range, int32 cost, int32 value) const;
	int32 GetTurnNumber() const;

	static FBaseStatusEffect* ApplyStatus(FBaseUnit* attacker, FBaseUnit* target, int32 cost, uint8 statusId);
	static bool RemoveStatus(FBaseUnit* attacker, FBaseUnit* target, int32 cost, uint8 statusId);
	static void GetStatus(FBaseUnit* unit, std::vector<FBaseStatusEffect*>& effects);
	static bool HasStatus(FBaseUnit* unit, uint8 statusId);

	// Action registry. Registering an id that already exists replaces it. Empty ids are rejected.
	bool RegisterAction(const FActionDef& action);
	bool UnregisterAction(const FName& id);
	const std::vector<FActionDef>& GetActions() const;
	// Validates (unit non-null, its team's turn and able to act, action registered, canUse, enough AP), calls
	// execute(unit, target); on true spends apCost, fires OnUnitActionPerformed + OnActionPerformed, then, when
	// endsUnitTurn, waits the unit (WaitUnit, so OnUnitWaited fires). On any failure nothing is spent.
	// Unlike OnResolveAttack, execute may mutate the battle (it is the action).
	bool PerformAction(FBaseUnit* unit, const FName& actionId, FGrid::FGridCoordinate target = {}) const;
	// Deprecated: delegates to PerformAction(unit, "default") when a client registered that id; otherwise keeps
	// the old stub behaviour (cost 1, no effect, OnUnitActionPerformed).
	bool DoUnitAction(FBaseUnit* unit) const;
	// Ends the unit's phase. Fails for null/dead units, units not on the current team and units that already waited.
	bool WaitUnit(FBaseUnit* unit) const;
	// Takes a living unit off the battle without killing it (an escape): it leaves its tile and the live and actable
	// units, keeps its health, fires OnUnitWithdrawn and no death event, and never makes a winner (a team that only
	// withdrew is not defeated). The unit is kept, so a state restore can put it back. Fails for null, dead or
	// withdrawn units. Any team, any phase.
	bool WithdrawUnit(FBaseUnit* unit) const;
	// Opt-in (default false): when true, a unit that waited cannot move or act until its team's next turn.
	void SetRequireWait(bool require);
	bool GetRequireWait() const;
	bool StartBattle(const FBattleStartData& data);
	void EndTurn();
	const FBattleQueries* GetQueryController() const { return &mQueries; }
	const FGrid* GetGrid() const;
	// FNV-1a 64 identity of the battle state (turn, team, units, statuses, tiles); the value FBattleHistory::Capture
	// stores in FBattleStateRecord::hash. 0 when there is no grid.
	uint64 GetStateHash() const;

private:
	// The shot itself, after the callers' checks: `attacker` fires its equipped weapon at `target` (range band, line of
	// fire, leaning out, the OnResolveAttack hook, damage, OnUnitDidAttacked) and spends `cost` action points. False
	// when it holds no weapon or the target is out of reach (nothing happens then).
	bool StrikeWithEquippedWeapon(FBaseUnit* attacker, FBaseUnit* target, int32 cost) const;

	template <class TCallback, class... TArgs>
	void Notify(const TCallback& callback, TArgs&&... args) const
	{
		if (!callback)
		{
			return;
		}
		FCallbackScope scope(mCallbackDepth);
		callback(std::forward<TArgs>(args)...);
	}

	struct FCallbackScope
	{
		int32& depth;
		explicit FCallbackScope(int32& d) : depth(d) { ++depth; }
		~FCallbackScope() { --depth; }
	};

	void InstallUnitHooks(FBaseUnit* unit);
	void UnitDied(const FBaseUnit* target) const;
	FAttackResult ResolveAttack(FBaseUnit* attacker, FBaseUnit* target, const FWeaponDef& weapon) const;

	std::vector<FActionDef> mActions;
	mutable bool mResolvingAttack = false; // true while OnResolveAttack runs (re-entrancy guard)
	mutable int32 mCallbackDepth = 0;      // > 0 while a client callback runs (a restore is refused then)
	bool mRestoring = false;               // true while a state restore runs

	int32 mTurnCount = 0;
	FBattleQueries mQueries;
	FBattlefieldData mBattlefield;
	FGrid* mpGrid;
	FTeamSystem mTeamSystem;
};
