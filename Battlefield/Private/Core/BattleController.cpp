#include "Core/BattleController.h"
#include <cassert>
#include "Core/TeamSystemHelper.h"
#include "Core/BattleStateCodec.h"
#include "Enums/Teams.h"
#include "Platform/BattlefieldLog.h"

FBattleController::FBattleController(FGrid* grid) :
	mQueries(&mTeamSystem, grid, &mBattlefield, &mActions),
	mBattlefield(&mTeamSystem),
	mpGrid(grid)
{
}

FBaseUnit* FBattleController::SpawnUnit(ETeams team, const FBaseUnit::FCombatStats& stats,
                                        const FBaseUnit::FTurnResources& resources,
                                        const FBaseUnit::FCombatWeapon& weapon,
                                        FGrid::FGridCoordinate position,
                                        const FName& name,
                                        const std::map<FName, int32>& attributes,
                                        const std::vector<FWeaponDef>& weapons)
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (mpGrid->IsBlocked(position))
	{
		BF_LOG(Error, "FBattleController/SpawnUnit: Failed To Spawn position (%d, %d) blocked",
		       position.x, position.y);
		return nullptr;
	}

	FTroupe* troupe = mBattlefield.GetTroupe(team);
	assert(troupe);
	FBaseUnit* unit = troupe->CreateActor<FUnit>(stats, resources, weapon, team);
	if (unit == nullptr)
	{
		BF_LOG(Error, "FBattleController/SpawnUnit: troupe->CreateActor Failed");
		return nullptr;
	}

	unit->SetName(name);
	if (!weapons.empty())
	{
		unit->SetWeapons(weapons);
	}
	for (const auto& [attrName, attrValue] : attributes)
	{
		unit->SetAttribute(attrName, attrValue);
	}

	bool moved = mpGrid->MoveUnitToTile(position, unit);
	if (!moved)
	{
		troupe->DestroyActor(unit);
		BF_LOG(Error, "FBattleController/SpawnUnit: failed to move actor");
		return nullptr;
	}
	Notify(OnUnitSpawned, unit, position);
	InstallUnitHooks(unit);

	return unit;
}

bool FBattleController::MoveUnit(FBaseUnit* unit, FGrid::FGridCoordinate destination) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!mTeamSystem.CanAct(unit))
	{
		return false;
	}

	int32 cost = unit->GetMovementCost(mpGrid, destination, true);
	if (cost < 0 || !unit->CanMove(cost))
	{
		return false;
	}
	const FGrid::FGridCoordinate from = mpGrid->GetUnitPosition(unit);
	if (mpGrid->MoveUnitToTile(destination, unit))
	{
		unit->SpendMovementPoints(cost);
		Notify(OnUnitMoved, FBattleMoveEvent{unit, from, destination});
		return true;
	}

	return false;
}

bool FBattleController::MoveUnitRaw(FBaseUnit* unit, FGrid::FGridCoordinate destination, int32 cost) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!mTeamSystem.CanAct(unit))
	{
		return false;
	}

	if (cost < 0 || !unit->CanMove(cost))
	{
		return false;
	}
	const FGrid::FGridCoordinate from = mpGrid->GetUnitPosition(unit);
	if (mpGrid->MoveUnitToTile(destination, unit))
	{
		unit->SpendMovementPoints(cost);
		Notify(OnUnitMoved, FBattleMoveEvent{unit, from, destination});
		return true;
	}

	return false;
}

bool FBattleController::AttackUnitWithWeapon(FBaseUnit* attacker, FBaseUnit* target) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!attacker || !target)
	{
		return false;
	}

	if (!TeamSystemHelper::IsHostile(attacker, target))
	{
		return false;
	}

	if (!mTeamSystem.CanAct(attacker))
	{
		return false;
	}

	int32 cost = attacker->GetWeaponAttackCost();
	if (!attacker->CanDoAction(cost))
	{
		return false;
	}
	FGrid::FGridCoordinate attackerPos = mpGrid->GetUnitPosition(attacker);
	FGrid::FGridCoordinate targetPos = mpGrid->GetUnitPosition(target);
	const FWeaponDef* weapon = attacker->GetEquippedWeapon();
	if (!weapon)
	{
		return false;
	}
	// In range and in line of fire, from the own tile or one the attacker leans out to (feature 15).
	FGrid::FGridCoordinate fireTile = attackerPos;
	if (!mpGrid->FindShot(attackerPos, targetPos, weapon->minRange, weapon->maxRange, fireTile))
	{
		return false;
	}

	const FAttackResult result = ResolveAttack(attacker, target, *weapon);
	const int32 damage = result.hit ? std::max(result.damage, 0) : 0;
	// A miss (or 0 damage) never reaches ReceiveDamage, so OnUnitDamaged does not fire.
	target->ReceiveDamage(damage);
	attacker->SpendActionPoints(cost);

	Notify(OnUnitDidAttacked, FBattleAttackEvent{attacker, target, damage, result.hit, result.critical, result.userValue});
	return true;
}

bool FBattleController::ReactionAttack(FBaseUnit* shooter, FBaseUnit* target) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!shooter || !target || shooter == target || !shooter->IsAlive() || !target->IsAlive())
	{
		return false;
	}
	if (!TeamSystemHelper::IsHostile(shooter, target))
	{
		return false;
	}
	const FWeaponDef* weapon = shooter->GetEquippedWeapon();
	if (!weapon)
	{
		return false;
	}
	// In range and in line of fire, from the own tile or one the shooter leans out to (feature 15), as in
	// AttackUnitWithWeapon; what differs is that no turn and no action points are involved.
	const FGrid::FGridCoordinate shooterPos = mpGrid->GetUnitPosition(shooter);
	FGrid::FGridCoordinate fireTile = shooterPos;
	if (!mpGrid->FindShot(shooterPos, mpGrid->GetUnitPosition(target), weapon->minRange, weapon->maxRange, fireTile))
	{
		return false;
	}

	const FAttackResult result = ResolveAttack(shooter, target, *weapon);
	const int32 damage = result.hit ? std::max(result.damage, 0) : 0;
	target->ReceiveDamage(damage);

	Notify(OnUnitDidAttacked, FBattleAttackEvent{shooter, target, damage, result.hit, result.critical, result.userValue});
	return true;
}

FAttackResult FBattleController::ResolveAttack(FBaseUnit* attacker, FBaseUnit* target,
                                               const FWeaponDef& weapon) const
{
	if (!OnResolveAttack)
	{
		FAttackResult result;
		result.damage = attacker->CalculateWeaponAttackDamage(mpGrid->GetUnitPosition(attacker),
		                                                      mpGrid->GetUnitPosition(target));
		return result;
	}

	assert(!mResolvingAttack && "OnResolveAttack must not trigger another attack resolution");
	mResolvingAttack = true;
	FCallbackScope scope(mCallbackDepth);
	const FAttackResult result = OnResolveAttack(*attacker, *target, weapon);
	mResolvingAttack = false;
	return result;
}

FAttackResult FBattleController::PreviewAttack(FBaseUnit* attacker, FBaseUnit* target) const
{
	FAttackResult none;
	none.hit = false;
	if (!attacker || !target)
	{
		return none;
	}

	const FWeaponDef* weapon = attacker->GetEquippedWeapon();
	if (!weapon)
	{
		return none;
	}
	return ResolveAttack(attacker, target, *weapon);
}

bool FBattleController::AttackUnitRaw(FBaseUnit* healer, FBaseUnit* target, int32 range, int32 cost, int32 damage) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!healer || !target)
	{
		return false;
	}

	if (!TeamSystemHelper::IsHostile(healer, target))
	{
		return false;
	}

	if (!mTeamSystem.CanAct(healer))
	{
		return false;
	}

	if (!healer->CanDoAction(cost))
	{
		return false;
	}
	FGrid::FGridCoordinate attackerPos = mpGrid->GetUnitPosition(healer);
	FGrid::FGridCoordinate targetPos = mpGrid->GetUnitPosition(target);
	if (mpGrid->GetDistance(attackerPos, targetPos) > range)
	{
		return false;
	}
	target->ReceiveDamage(damage);
	healer->SpendActionPoints(cost);

	Notify(OnUnitDidAttacked, FBattleAttackEvent{healer, target, damage});
	return true;
}

bool FBattleController::StrayHit(FBaseUnit* shooter, FBaseUnit* victim, int32 damage) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!shooter || !victim || shooter == victim || !victim->IsAlive())
	{
		return false;
	}

	const int32 applied = std::max(damage, 0);
	victim->ReceiveDamage(applied);
	Notify(OnUnitDidAttacked, FBattleAttackEvent{shooter, victim, applied});
	return true;
}

bool FBattleController::HealUnitRaw(FBaseUnit* attacker, FBaseUnit* target, int32 range, int32 cost, int32 value) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!attacker || !target)
	{
		return false;
	}

	if (TeamSystemHelper::IsHostile(attacker, target))
	{
		return false;
	}

	if (!mTeamSystem.CanAct(attacker))
	{
		return false;
	}

	if (!attacker->CanDoAction(cost))
	{
		return false;
	}
	FGrid::FGridCoordinate attackerPos = mpGrid->GetUnitPosition(attacker);
	FGrid::FGridCoordinate targetPos = mpGrid->GetUnitPosition(target);
	if (mpGrid->GetDistance(attackerPos, targetPos) > range)
	{
		return false;
	}
	target->ReceiveHeal(value);
	attacker->SpendActionPoints(cost);

	Notify(OnUnitDidHealed, FBattleHealEvent{attacker, target, value});
	return true;
}

int32 FBattleController::GetTurnNumber() const
{
	return mTurnCount;
}

FBaseStatusEffect* FBattleController::ApplyStatus(FBaseUnit* attacker, FBaseUnit* target, int32 cost, uint8 statusId)
{
	if (cost < 0 || !attacker->CanDoAction(cost))
	{
		return nullptr;
	}

	if (FBaseStatusEffect* statusEffects = target->AddStatusEffect(statusId))
	{
		attacker->SpendMovementPoints(cost);
		return statusEffects;
	}

	return nullptr;
}

bool FBattleController::RemoveStatus(FBaseUnit* attacker, FBaseUnit* target, int32 cost, uint8 statusId)
{
	if (cost < 0 || !attacker->CanDoAction(cost))
	{
		return false;
	}

	if (target->RemoveStatusEffect(statusId))
	{
		attacker->SpendMovementPoints(cost);
		return true;
	}

	return false;
}

void FBattleController::GetStatus(FBaseUnit* unit, std::vector<FBaseStatusEffect*>& effects)
{
	unit->GetStatusEffects(effects);
}

bool FBattleController::HasStatus(FBaseUnit* unit, uint8 statusId)
{
	return unit->HasStatusType(statusId);
}

bool FBattleController::RegisterAction(const FActionDef& action)
{
	if (action.id.empty())
	{
		return false;
	}

	for (FActionDef& existing : mActions)
	{
		if (existing.id == action.id)
		{
			existing = action;
			return true;
		}
	}
	mActions.push_back(action);
	return true;
}

bool FBattleController::UnregisterAction(const FName& id)
{
	auto it = std::find_if(mActions.begin(), mActions.end(), [&](const FActionDef& a) { return a.id == id; });
	if (it == mActions.end())
	{
		return false;
	}
	mActions.erase(it);
	return true;
}

const std::vector<FActionDef>& FBattleController::GetActions() const
{
	return mActions;
}

bool FBattleController::PerformAction(FBaseUnit* unit, const FName& actionId, FGrid::FGridCoordinate target) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!unit)
	{
		return false;
	}

	auto it = std::find_if(mActions.begin(), mActions.end(), [&](const FActionDef& a) { return a.id == actionId; });
	if (it == mActions.end())
	{
		return false;
	}
	// Copy: execute is allowed to change the registry, which would invalidate the iterator.
	const FActionDef action = *it;

	if (action.apCost < 0 || !mTeamSystem.CanAct(unit) || !unit->CanDoAction(action.apCost))
	{
		return false;
	}
	{
		FCallbackScope scope(mCallbackDepth);
		if (action.canUse && !action.canUse(*unit))
		{
			return false;
		}
		if (action.execute && !action.execute(*unit, target))
		{
			return false;
		}
	}

	if (action.apCost > 0)
	{
		unit->SpendActionPoints(action.apCost);
	}
	Notify(OnUnitActionPerformed, unit);
	Notify(OnActionPerformed, unit, action.id);
	if (action.endsUnitTurn)
	{
		WaitUnit(unit);
	}
	return true;
}

bool FBattleController::DoUnitAction(FBaseUnit* unit) const
{
	for (const FActionDef& action : mActions)
	{
		if (action.id == kDefaultActionId)
		{
			return PerformAction(unit, kDefaultActionId);
		}
	}

	if (!mTeamSystem.CanAct(unit))
	{
		return false;
	}

	int32 cost = unit->GetActionCost();
	if (!unit->CanDoAction(cost))
	{
		return false;
	}
	unit->DoAction();
	unit->SpendActionPoints(cost);
	Notify(OnUnitActionPerformed, unit);
	return true;
}

bool FBattleController::WaitUnit(FBaseUnit* unit) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!unit || !unit->IsAlive() || unit->HasWaited())
	{
		return false;
	}

	if (!mTeamSystem.CanAct(unit, false))
	{
		return false;
	}

	unit->Wait();
	Notify(OnUnitWaited, unit);
	return true;
}

bool FBattleController::WithdrawUnit(FBaseUnit* unit) const
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	if (!unit || !unit->IsAlive())
	{
		return false;
	}
	mpGrid->RemoveUnitFromTile(unit);
	unit->mWithdrawn = true;
	Notify(OnUnitWithdrawn, unit);
	return true;
}

void FBattleController::SetRequireWait(bool require)
{
	mTeamSystem.SetRequireWait(require);
}

bool FBattleController::GetRequireWait() const
{
	return mTeamSystem.GetRequireWait();
}

bool FBattleController::StartBattle(const FBattleStartData& data)
{
	mBattlefield.Clear();
	mpGrid->ClearUnits();
	for (auto unit : data.units)
	{
		if (unit.team == ETeams::Null || unit.team == ETeams::Length)
		{
			BF_LOG(Error, "FBattleController/StartBattle: Invalid Team %d", static_cast<int>(unit.team));
			return false;
		}
		FBaseUnit* createdUnit = SpawnUnit(unit.team, unit.combatStats, unit.turnResources, unit.weapon, unit.position,
		                                      unit.name, unit.attributes, unit.weapons);
		if (!createdUnit)
		{
			BF_LOG(Error, "FBattleController/StartBattle: Failed To create Unit");
			return false;
		}
	}

	Notify(OnBattleStarted, data);
	return true;
}

void FBattleController::EndTurn()
{
	assert(!mResolvingAttack && "mutating the battle from OnResolveAttack");
	Notify(OnTurnEnded, mTeamSystem.GetCurrentTeam());

	mTeamSystem.EndTurn();
	mTurnCount++;
	Notify(OnTurnStarted, mTeamSystem.GetCurrentTeam());
}

void FBattleController::InstallUnitHooks(FBaseUnit* unit)
{
	unit->OnDeath = [this](const FBaseUnit* target)
	{
		UnitDied(target);
	};
	unit->OnReceiveDamage = [this](const FBaseUnit* target, int32 damage)
	{
		Notify(OnUnitDamaged, FBattleDamageEvent{target, damage});
	};
	unit->OnReceivedHeal = [this](const FBaseUnit* target, int32 value)
	{
		Notify(OnUnitHealed, FBattleHealedEvent{target, value});
	};
	unit->OnStatusAdded = [this](const FBaseUnit* target, uint8 effect)
	{
		Notify(OnStatusAdded, target, effect);
	};
	unit->OnStatusRemoved = [this](const FBaseUnit* target, uint8 effect)
	{
		Notify(OnStatusRemoved, target, effect);
	};
	unit->OnStatusTriggered = [this](const FBaseUnit* target, uint8 effect)
	{
		Notify(OnStatusTriggered, target, effect);
	};

}

uint64 FBattleController::GetStateHash() const
{
	if (!mpGrid)
	{
		return 0;
	}
	return FBattleStateCodec::Encode(*this, nullptr, {}, nullptr);
}

const FGrid* FBattleController::GetGrid() const
{
	return mpGrid;
}

void FBattleController::UnitDied(const FBaseUnit* target) const
{
	mpGrid->RemoveUnitFromTile(target);
	Notify(OnUnitDied, target);
	if (mQueries.HasWinner())
	{
		Notify(OnWinnerDeclared, mQueries.GetWinner());
		Notify(OnBattleEnded, mQueries.GetWinner());
	}
}
