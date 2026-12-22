// Reservations, simultaneous moves and transactions of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

bool FBattlefield::Reserve(uint32 unitId, const std::vector<FSpot>& cells)
{
	const FUnitRecord* unit = GetUnit(unitId);
	if (unit == nullptr || cells.empty())
	{
		return false;
	}
	for (const FSpot& cell : cells)
	{
		const uint32 occupant = GetUnitAt(cell);
		const uint32 holder = GetReservation(cell);
		if (!IsOpenGround(cell) || IsRestricted(cell, false) || (occupant != 0 && occupant != unitId) ||
			(holder != 0 && holder != unitId) || Collides(cell, 0.0f, unit->height, unitId))
		{
			return false;
		}
	}
	std::erase_if(mState->reserved, [unitId](const auto& entry) { return entry.second == unitId; });
	for (const FSpot& cell : cells)
	{
		mState->reserved[{cell.layer, cell.x, cell.y}] = unitId;
	}
	Publish(EBattlefieldChange::Reservation, unitId, cells.front());
	return true;
}

bool FBattlefield::Release(uint32 unitId)
{
	if (std::erase_if(mState->reserved, [unitId](const auto& entry) { return entry.second == unitId; }) == 0)
	{
		return false;
	}
	Publish(EBattlefieldChange::Reservation, unitId, {});
	return true;
}

uint32 FBattlefield::GetReservation(const FSpot& spot) const
{
	const auto found = mState->reserved.find({spot.layer, spot.x, spot.y});
	return found == mState->reserved.end() ? 0 : found->second;
}

std::vector<FSpot> FBattlefield::GetReservedCells(uint32 unitId) const
{
	std::vector<FSpot> cells;
	for (const auto& [key, holder] : mState->reserved)
	{
		if (holder == unitId)
		{
			cells.push_back({std::get<0>(key), std::get<1>(key), std::get<2>(key)});
		}
	}
	return cells;
}

std::vector<FMoveConflict> FBattlefield::PlaceMoves(const std::vector<FMoveOrder>& orders)
{
	std::vector<FMoveConflict> conflicts;
	std::vector<FMoveOrder> valid;
	std::set<uint32> movers;
	for (const FMoveOrder& order : orders)
	{
		if (GetUnit(order.unitId) == nullptr)
		{
			conflicts.push_back({EMoveConflict::UnknownUnit, order.unitId, 0, order.destination});
		}
		else if (!movers.insert(order.unitId).second)
		{
			conflicts.push_back({EMoveConflict::DuplicateUnit, order.unitId, order.unitId, order.destination});
		}
		else
		{
			valid.push_back(order);
		}
	}

	// Two one-step moves whose middle points meet run through each other: a swap or a crossed diagonal.
	const auto isStep = [](const FSpot& from, const FSpot& to)
	{
		return from.layer == to.layer && from != to && std::abs(from.x - to.x) <= 1 && std::abs(from.y - to.y) <= 1;
	};
	for (size_t i = 0; i < valid.size(); ++i)
	{
		const FSpot first = GetUnit(valid[i].unitId)->origin;
		const FSpot& firstEnd = valid[i].destination;
		for (size_t j = i + 1; j < valid.size(); ++j)
		{
			const FSpot second = GetUnit(valid[j].unitId)->origin;
			const FSpot& secondEnd = valid[j].destination;
			if (isStep(first, firstEnd) && isStep(second, secondEnd) && first.layer == second.layer &&
				first.x + static_cast<int64>(firstEnd.x) == second.x + static_cast<int64>(secondEnd.x) &&
				first.y + static_cast<int64>(firstEnd.y) == second.y + static_cast<int64>(secondEnd.y))
			{
				conflicts.push_back({EMoveConflict::Crossing, valid[j].unitId, valid[i].unitId, secondEnd});
			}
		}
	}

	const auto mark = [&](const std::vector<FSpot>& cells, uint32 id)
	{
		for (const FSpot& cell : cells)
		{
			FState::FLayer& layer = mState->layers[cell.layer];
			layer.occupant[layer.Index(cell.x, cell.y)] = id;
		}
	};
	for (const FMoveOrder& order : valid)
	{
		mark(CellsOf(*GetUnit(order.unitId)), 0);
	}
	// A refused mover stays where it stood, which may block a move already accepted, so place them all again
	// until nothing new is refused. The refused ones go back first.
	std::set<uint32> stayed;
	std::vector<FSpot> arrived;
	for (bool again = true; again;)
	{
		again = false;
		for (const FMoveOrder& order : valid)
		{
			if (stayed.contains(order.unitId))
			{
				continue;
			}
			FUnitRecord moved = *GetUnit(order.unitId);
			moved.origin = order.destination;
			if (CanOccupy(moved))
			{
				const std::vector<FSpot> cells = CellsOf(moved);
				mark(cells, order.unitId);
				arrived.insert(arrived.end(), cells.begin(), cells.end());
				continue;
			}
			FMoveConflict conflict{EMoveConflict::Blocked, order.unitId, 0, order.destination};
			for (const FSpot& cell : CellsOf(moved))
			{
				const uint32 occupant = GetUnitAt(cell);
				const uint32 holder = GetReservation(cell);
				if (occupant != 0 && occupant != order.unitId)
				{
					// A mover is only on the map again once it has arrived.
					conflict.reason = movers.contains(occupant) && !stayed.contains(occupant)
						                  ? EMoveConflict::SharedDestination
						                  : EMoveConflict::Occupied;
					conflict.otherId = occupant;
					conflict.spot = cell;
					break;
				}
				if (holder != 0 && holder != order.unitId)
				{
					conflict.reason = EMoveConflict::Reserved;
					conflict.otherId = holder;
					conflict.spot = cell;
					break;
				}
			}
			conflicts.push_back(conflict);
			stayed.insert(order.unitId);
			mark(arrived, 0);
			arrived.clear();
			for (const FMoveOrder& other : valid)
			{
				if (stayed.contains(other.unitId))
				{
					mark(CellsOf(*GetUnit(other.unitId)), other.unitId);
				}
			}
			again = true;
			break;
		}
	}
	for (const FMoveOrder& order : valid)
	{
		if (!stayed.contains(order.unitId))
		{
			mState->units.at(order.unitId).origin = order.destination;
			Publish(EBattlefieldChange::UnitMoved, order.unitId, order.destination);
		}
	}
	return conflicts;
}

std::vector<FMoveConflict> FBattlefield::CheckMoves(const std::vector<FMoveOrder>& orders) const
{
	FBattlefield trial; // no listeners, and only the current state is copied
	trial.mState = std::make_unique<FState>(*mState);
	return trial.PlaceMoves(orders);
}

bool FBattlefield::ApplyMoves(const std::vector<FMoveOrder>& orders, std::vector<FMoveConflict>* conflicts)
{
	return Transact([&](FBattlefield& field)
	{
		std::vector<FMoveConflict> found = field.PlaceMoves(orders);
		const bool ok = found.empty();
		if (conflicts)
		{
			*conflicts = std::move(found);
		}
		if (ok)
		{
			for (const FMoveOrder& order : orders)
			{
				field.Release(order.unitId);
			}
		}
		return ok;
	});
}

bool FBattlefield::Transact(const std::function<bool(FBattlefield&)>& edits)
{
	if (!edits)
	{
		return false;
	}
	auto before = std::make_unique<FState>(*mState);
	const size_t mark = mPending.size();
	const auto undo = [&]
	{
		mState = std::move(before);
		mPending.resize(mark);
	};

	bool ok = false;
	++mTransactionDepth;
	try
	{
		ok = edits(*this);
	}
	catch (...)
	{
		--mTransactionDepth;
		undo();
		throw;
	}
	--mTransactionDepth;

	if (!ok)
	{
		undo();
		return false;
	}
	if (mTransactionDepth == 0)
	{
		// Taken first: a listener may start the next change.
		const std::vector<FBattlefieldChange> notices = std::move(mPending);
		mPending.clear();
		for (const FBattlefieldChange& change : notices)
		{
			Notify(change);
		}
	}
	return true;
}
