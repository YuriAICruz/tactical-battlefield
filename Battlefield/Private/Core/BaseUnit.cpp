#include "Core/BaseUnit.h"
#include "Core/TeamSystemHelper.h"
#include "Core/StatusEffects/BaseStatusEffect.h"
#include "Core/StatusEffects/StatusEffect.h"

FBaseUnit::FBaseUnit(const uint32& unitId) : FGridEntity(unitId)
{
}

bool FBaseUnit::IsEnemy(const FBaseUnit* actor) const
{
	return TeamSystemHelper::IsHostile(this, actor);
}

bool FBaseUnit::IsAlive() const
{
	return mBaseCombatStats.health > 0 && !mWithdrawn;
}

void FBaseUnit::ReceiveDamage(int32 damage)
{
	if (damage <= 0)
	{
		return;
	}

	if (!IsAlive())
	{
		return;
	}
	mBaseCombatStats.health = std::max(mBaseCombatStats.health - damage, 0);
	if (OnReceiveDamage)
	{
		OnReceiveDamage(this, damage);
	}
	if (!IsAlive())
	{
		if (OnDeath) OnDeath(this);
	}
}

void FBaseUnit::ReceiveHeal(int32 heal)
{
	if (heal <= 0)
	{
		return;
	}

	if (!IsAlive())
	{
		return;
	}

	mBaseCombatStats.health = std::min(mBaseCombatStats.health + heal, GetMaxHealth());
	if (OnReceivedHeal)
	{
		OnReceivedHeal(this, heal);
	}
}

int32 FBaseUnit::CalculateWeaponAttackDamage(FGrid::FGridCoordinate position, FGrid::FGridCoordinate targetPosition) const
{
	// TODO: Create a BP way to do this calculation on the weapon
	int32 distance = GetDistance(position, targetPosition);
	float mul = std::min(1, mBaseCombatStats.aim / distance);
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon ? weapon->baseDamage * mul : 0;
}

bool FBaseUnit::InRange(FGrid::FGridCoordinate position, FGrid::FGridCoordinate targetPosition) const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon && weapon->IsInRange(GetDistance(position, targetPosition));
}

int32 FBaseUnit::GetMovementCost(const FGrid* grid, FGrid::FGridCoordinate destination, bool passThroughAllies) const
{
	FGrid::FGridCoordinate start = grid->GetUnitPosition(this);
	return grid->GetWeightedDistance(start, destination, true, passThroughAllies ? GetTeam() : ETeams::Null);
}

bool FBaseUnit::CanMove(int32 cost) const
{
	if (mCurrentTurnResources.move < cost)
	{
		return false;
	}

	return IsAlive();
}

bool FBaseUnit::CanDoAction(int32 cost) const
{
	if (mCurrentTurnResources.ap < cost)
	{
		return false;
	}

	return IsAlive();
}

bool FBaseUnit::CanAttack(int32 cost) const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	if (!weapon)
	{
		return false;
	}
	int32 atkCost = weapon->apCost + cost;
	if (mCurrentTurnResources.ap < atkCost)
	{
		return false;
	}
	return true;
}

int32 FBaseUnit::GetActionCost()
{
	//TODO: not yet implemented
	return 1;
}

void FBaseUnit::DoAction()
{
	//TODO: not yet implemented
}

int32 FBaseUnit::GetHealth() const
{
	return mBaseCombatStats.health;
}

int FBaseUnit::GetMaxHealth() const
{
	return mBaseCombatStats.maxHealth;
}

int32 FBaseUnit::GetMovementPoints() const
{
	return mCurrentTurnResources.move;
}

int32 FBaseUnit::GetMaxMovementPoints() const
{
	return mBaseTurnResources.move;
}

bool FBaseUnit::SpendMovementPoints(int32 value)
{
	if (value <= 0)
	{
		return false;
	}

	if (mCurrentTurnResources.move < value)
	{
		return false;
	}

	mCurrentTurnResources.move -= value;
	return true;
}

bool FBaseUnit::GrantMovementPoints(int32 value)
{
	if (value <= 0)
	{
		return false;
	}

	mCurrentTurnResources.move += value;
	return true;
}

int32 FBaseUnit::GetActionPoints() const
{
	return mCurrentTurnResources.ap;
}

int32 FBaseUnit::GetMaxActionPoints() const
{
	return mBaseTurnResources.ap;
}

bool FBaseUnit::SpendActionPoints(int32 value)
{
	if (value <= 0)
	{
		return false;
	}

	if (mCurrentTurnResources.ap < value)
	{
		return false;
	}

	mCurrentTurnResources.ap -= value;
	return true;
}

FBaseStatusEffect* FBaseUnit::AddStatusEffect(uint8 StatusId)
{
	if (HasStatusType(StatusId))
	{
		return nullptr;
	}

	return AddStatusEffect(std::make_unique<FStatusEffect>(this, StatusId));
}

FBaseStatusEffect* FBaseUnit::AddStatusEffect(std::unique_ptr<FBaseStatusEffect> newEffect)
{
	if (!newEffect || newEffect->GetUnit() != this || HasStatusType(newEffect->GetType()))
	{
		return nullptr;
	}

	for (uint8 i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (mStatusEffectsBuffer[i])
		{
			continue;
		}

		mStatusEffectsBuffer[i] = std::move(newEffect);
		FBaseStatusEffect* effect = mStatusEffectsBuffer[i].get();

		if (OnStatusAdded)
		{
			OnStatusAdded(this, effect->GetType());
		}

		return effect;
	}
	return nullptr;
}

bool FBaseUnit::RemoveStatusEffect(uint8 type)
{
	bool success = false;
	for (int i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (mStatusEffectsBuffer[i] && mStatusEffectsBuffer[i]->GetType() == type)
		{
			if (OnStatusRemoved)
			{
				OnStatusRemoved(this, type);
			}

			mStatusEffectsBuffer[i].reset();
			success = true;
			break;
		}
	}
	return success;
}

FBaseStatusEffect* FBaseUnit::GetStatusEffect(uint8 type) const
{
	for (int i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (mStatusEffectsBuffer[i] && mStatusEffectsBuffer[i]->GetType() == type)
		{
			return mStatusEffectsBuffer[i].get();
		}
	}

	return nullptr;
}

void FBaseUnit::GetStatusEffects(std::vector<FBaseStatusEffect*>& effects) const
{
	effects.clear();
	effects.reserve(MAX_EFFECTS_PER_UNIT);
	for (int i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (mStatusEffectsBuffer[i])
		{
			effects.push_back(mStatusEffectsBuffer[i].get());
		}
	}
}

void FBaseUnit::AddStatusTurnTicks()
{
	for (int i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (!mStatusEffectsBuffer[i])
		{
			continue;
		}
		if (OnStatusTriggered)
		{
			OnStatusTriggered(this, mStatusEffectsBuffer[i]->GetType());
		}
		mStatusEffectsBuffer[i]->AddTurnTick(this);
	}
}

bool FBaseUnit::HasStatusType(uint8 type) const
{
	for (int i = 0; i < MAX_EFFECTS_PER_UNIT; ++i)
	{
		if (mStatusEffectsBuffer[i] && mStatusEffectsBuffer[i]->GetType() == type)
		{
			return true;
		}
	}
	return false;
}

void FBaseUnit::ResetTurnStats()
{
	mCurrentTurnResources.move = mBaseTurnResources.move;
	mCurrentTurnResources.ap = mBaseTurnResources.ap;
	mHasWaited = false;

	AddStatusTurnTicks();
}

void FBaseUnit::Wait()
{
	mHasWaited = true;
}

bool FBaseUnit::HasWaited() const
{
	return mHasWaited;
}

bool FBaseUnit::CanAct() const
{
	if (mHasWaited)
	{
		return false;
	}

	return CanMove() || CanDoAction();
}

void FBaseUnit::SetAttribute(const FName& name, int32 value)
{
	mAttributes[name] = value;
}

int32 FBaseUnit::GetAttribute(const FName& name, int32 defaultValue) const
{
	auto it = mAttributes.find(name);
	return it != mAttributes.end() ? it->second : defaultValue;
}

bool FBaseUnit::HasAttribute(const FName& name) const
{
	return mAttributes.find(name) != mAttributes.end();
}

const std::map<FName, int32>& FBaseUnit::GetAttributes() const
{
	return mAttributes;
}

const FName& FBaseUnit::GetTag() const
{
	return mTag;
}

void FBaseUnit::SetTag(const FName& tag)
{
	mTag = tag;
}

const FName& FBaseUnit::GetName() const
{
	return mName;
}

void FBaseUnit::SetName(const FName& name)
{
	mName = name;
}

int32 FBaseUnit::GetWeaponAttackCost() const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon ? weapon->apCost : 0;
}

int32 FBaseUnit::GetWeaponBaseDamage() const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon ? weapon->baseDamage : 0;
}

int32 FBaseUnit::GetWeaponAttackRange() const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon ? weapon->maxRange : 0;
}

int32 FBaseUnit::GetWeaponMinRange() const
{
	const FWeaponDef* weapon = GetEquippedWeapon();
	return weapon ? weapon->minRange : 0;
}

void FBaseUnit::AddWeapon(const FWeaponDef& weapon)
{
	mWeapons.push_back(weapon);
}

bool FBaseUnit::RemoveWeapon(int32 index)
{
	if (index < 0 || index >= static_cast<int32>(mWeapons.size()))
	{
		return false;
	}

	mWeapons.erase(mWeapons.begin() + index);
	if (index < mEquippedWeapon)
	{
		--mEquippedWeapon;
	}
	else if (index == mEquippedWeapon)
	{
		mEquippedWeapon = 0;
	}
	return true;
}

const std::vector<FWeaponDef>& FBaseUnit::GetWeapons() const
{
	return mWeapons;
}

bool FBaseUnit::EquipWeapon(int32 index)
{
	if (index < 0 || index >= static_cast<int32>(mWeapons.size()))
	{
		return false;
	}

	mEquippedWeapon = index;
	return true;
}

int32 FBaseUnit::GetEquippedWeaponIndex() const
{
	return mEquippedWeapon;
}

const FWeaponDef* FBaseUnit::GetEquippedWeapon() const
{
	if (mEquippedWeapon < 0 || mEquippedWeapon >= static_cast<int32>(mWeapons.size()))
	{
		return nullptr;
	}
	return &mWeapons[mEquippedWeapon];
}

void FBaseUnit::SetWeapons(const std::vector<FWeaponDef>& weapons)
{
	mWeapons = weapons;
	mEquippedWeapon = 0;
}

int32 FBaseUnit::GetVisionRange() const
{
	//TODO: implement something for the vision system, if will have one.
	return mCurrentTurnResources.move;
}

void FBaseUnit::ResetHealth()
{
	mBaseCombatStats.health = mBaseCombatStats.maxHealth;
}

void FBaseUnit::SetCombatStats(const FCombatStats& combatStats, const FTurnResources& turnResources)
{
	mBaseCombatStats = combatStats;
	mBaseTurnResources = turnResources;
	ResetTurnStats();
}

void FBaseUnit::SetCombatWeapon(const FCombatWeapon& combatWeapon)
{
	// Back-compat: the single legacy weapon becomes the weapon at index 0 (range 1..range).
	FWeaponDef weapon;
	weapon.baseDamage = combatWeapon.baseDamage;
	weapon.apCost = combatWeapon.baseCost;
	weapon.minRange = 1;
	weapon.maxRange = combatWeapon.range;
	SetWeapons({weapon});
}

int32 FBaseUnit::GetDistance(FGrid::FGridCoordinate position, FGrid::FGridCoordinate targetPosition)
{
	return std::max(1, std::abs(position.x - targetPosition.x) + std::abs(position.y - targetPosition.y));
}
