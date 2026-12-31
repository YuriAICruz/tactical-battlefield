// Time: schedules and their policies. Place: restrictions and availability.

#include "Economy/Economy.h"

#include <algorithm>
#include <limits>

#include "Economy/Util.h"

namespace
{
bool HasValidTerms(const FSchedule& schedule)
{
	return EconomyUtil::IsValidId(schedule.id) && schedule.amount > 0 && schedule.next >= 0 && schedule.every >= 0 &&
		schedule.upTo >= 0 && schedule.maxCatchUp >= 1 && schedule.maxCatchUp <= 1000 && schedule.from != schedule.to &&
		(schedule.every != 0 || schedule.unpaid != EUnpaidPolicy::Debt) && !EconomyUtil::IsSystemId(schedule.from) &&
		!EconomyUtil::IsSystemId(schedule.to);
}
}

EEconomyError FEconomy::CheckScheduleLocked(const FSchedule& schedule) const
{
	for (const std::string* storage : {&schedule.from, &schedule.to})
	{
		if (!storage->empty() && mState.storages.count(*storage) == 0)
		{
			return EEconomyError::UnknownAccount;
		}
	}
	const auto resource = mState.resources.find(schedule.resource);
	if (resource == mState.resources.end() || resource->second.retired)
	{
		return EEconomyError::UnknownResource;
	}
	return EEconomyError::None;
}

EEconomyError FEconomy::AddSchedule(const FSchedule& schedule)
{
	if (!HasValidTerms(schedule))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.schedules.count(schedule.id) != 0)
	{
		return EEconomyError::DuplicateId;
	}
	if (const EEconomyError error = CheckScheduleLocked(schedule); error != EEconomyError::None)
	{
		return error;
	}
	FSchedule added = schedule;
	added.owed = 0;
	added.order = ++mState.nextScheduleOrder;
	mState.schedules[added.id] = added;
	return EEconomyError::None;
}

EEconomyError FEconomy::ReplaceSchedule(const FSchedule& schedule)
{
	if (!HasValidTerms(schedule))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.schedules.find(schedule.id);
	if (found == mState.schedules.end())
	{
		return EEconomyError::InvalidArgument;
	}
	if (const EEconomyError error = CheckScheduleLocked(schedule); error != EEconomyError::None)
	{
		return error;
	}
	FSchedule replaced = schedule;
	replaced.next = found->second.next;
	replaced.paused = found->second.paused;
	replaced.order = found->second.order;
	replaced.owed = schedule.unpaid == EUnpaidPolicy::Debt ? found->second.owed : 0;
	found->second = replaced;
	return EEconomyError::None;
}

EEconomyError FEconomy::CancelSchedule(const std::string& id)
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.schedules.erase(id) != 0 ? EEconomyError::None : EEconomyError::InvalidArgument;
}

EEconomyError FEconomy::PauseSchedule(const std::string& id)
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.schedules.find(id);
	if (found == mState.schedules.end())
	{
		return EEconomyError::InvalidArgument;
	}
	found->second.paused = true;
	return EEconomyError::None;
}

EEconomyError FEconomy::ResumeSchedule(const std::string& id)
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.schedules.find(id);
	if (found == mState.schedules.end() || !found->second.paused)
	{
		return EEconomyError::InvalidArgument;
	}
	FSchedule& schedule = found->second;
	schedule.paused = false;
	// Unless the paused periods are to be paid, continue with the first one still ahead.
	if (!schedule.payPaused && schedule.every > 0 && schedule.next <= mState.tick)
	{
		const int64_t passed = (mState.tick - schedule.next) / schedule.every + 1;
		schedule.next = EconomyUtil::AddSaturated(schedule.next, EconomyUtil::MulSaturated(passed, schedule.every));
	}
	return EEconomyError::None;
}

std::optional<FSchedule> FEconomy::FindSchedule(const std::string& id) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.schedules.find(id);
	if (found == mState.schedules.end())
	{
		return std::nullopt;
	}
	return found->second;
}

void FEconomy::RunScheduleLocked(FSchedule& schedule, std::vector<FEconomyResult>& results)
{
	const std::string from = schedule.from.empty() ? EconomyAccounts::kMint : schedule.from;
	const std::string to = schedule.to.empty() ? EconomyAccounts::kSink : schedule.to;
	int64_t due = EconomyUtil::AddSaturated(schedule.amount, schedule.owed);
	if (schedule.upTo != std::numeric_limits<int64_t>::max())
	{
		const int64_t held = std::max<int64_t>(StorageBalanceLocked(to, schedule.resource), 0);
		due = std::min(due, std::max<int64_t>(schedule.upTo - held, 0));
	}
	if (due <= 0)
	{
		return;
	}
	int64_t paid = 0;
	const auto pay = [this, &schedule, &from, &to, &results, &paid](int64_t amount)
	{
		const FEconomyResult result =
			MoveLocked(ETransactionType::Scheduled, from, to, {{schedule.resource, amount}}, {});
		if (result)
		{
			paid = result.left.empty() ? amount : amount - result.left[0].amount;
			results.push_back(result);
		}
		return static_cast<bool>(result);
	};
	if (!pay(due) && schedule.unpaid != EUnpaidPolicy::Skip && !schedule.from.empty())
	{
		const auto source = mState.storages.find(from);
		if (source != mState.storages.end())
		{
			const int64_t able =
				std::min(due, SpendableLocked(from, source->second.account, schedule.resource, {}));
			if (able > 0)
			{
				pay(able);
			}
		}
	}
	schedule.owed = schedule.unpaid == EUnpaidPolicy::Debt ? due - paid : 0;
}

EEconomyError FEconomy::AdvanceTo(int64_t tick)
{
	std::vector<FEconomyResult> results;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (tick < mState.tick)
		{
			return EEconomyError::InvalidArgument; // time does not go back
		}
		struct FRun
		{
			int64_t at;
			uint64_t order;
			std::string id;
			bool loan = false;
		};
		std::vector<FRun> runs;
		std::vector<std::string> finished;
		for (auto& [id, schedule] : mState.schedules)
		{
			if (schedule.paused || schedule.next > tick)
			{
				continue;
			}
			if (schedule.every == 0)
			{
				if (schedule.missed != EMissedPolicy::Skip || schedule.next == tick)
				{
					runs.push_back({schedule.next, schedule.order, id});
				}
				finished.push_back(id);
				continue;
			}
			const int64_t periods = (tick - schedule.next) / schedule.every; // after the first due one
			const int64_t last = schedule.next + periods * schedule.every;
			int64_t count = schedule.missed == EMissedPolicy::RunAll
				? std::min<int64_t>(EconomyUtil::AddSaturated(periods, 1), schedule.maxCatchUp)
				: 1;
			if (schedule.missed == EMissedPolicy::Skip && last != tick)
			{
				count = 0;
			}
			for (int64_t i = count - 1; i >= 0; --i)
			{
				runs.push_back({last - i * schedule.every, schedule.order, id});
			}
			schedule.next = EconomyUtil::AddSaturated(last, schedule.every);
		}
		for (auto& [id, loan] : mState.loans)
		{
			// Every period counts, up to a bound that no real game reaches in one step.
			for (int i = 0; i < 10000 && loan.next <= tick && (loan.outstanding > 0 || loan.interest > 0 || loan.penalty > 0);
				++i)
			{
				runs.push_back({loan.next, loan.order, id, true});
				loan.next = EconomyUtil::AddSaturated(loan.next, loan.period);
			}
		}
		std::sort(runs.begin(), runs.end(), [](const FRun& a, const FRun& b)
		{
			return a.at != b.at ? a.at < b.at : a.order < b.order;
		});
		for (const FRun& run : runs)
		{
			mState.tick = std::max(mState.tick, run.at); // records keep the tick they were due
			if (run.loan)
			{
				AccrueLocked(mState.loans.at(run.id));
			}
			else
			{
				RunScheduleLocked(mState.schedules.at(run.id), results);
			}
		}
		for (const std::string& id : finished)
		{
			mState.schedules.erase(id);
		}
		mState.tick = tick;
	}
	for (const FEconomyResult& result : results)
	{
		Notify(result);
	}
	return EEconomyError::None;
}

EEconomyError FEconomy::SetRestriction(const std::string& resource, const FRestriction& restriction)
{
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.resources.count(resource) == 0)
	{
		return EEconomyError::UnknownResource;
	}
	if (restriction.regions.empty() && restriction.factions.empty() && restriction.establishments.empty())
	{
		mState.restrictions.erase(resource);
	}
	else
	{
		mState.restrictions[resource] = restriction;
	}
	return EEconomyError::None;
}

EEconomyError FEconomy::SetUnavailable(const std::string& resource, const std::string& region, int64_t untilTick)
{
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.resources.count(resource) == 0)
	{
		return EEconomyError::UnknownResource;
	}
	mState.unavailable[{resource, region}] = untilTick;
	return EEconomyError::None;
}

EEconomyError FEconomy::RestoreAvailability(const std::string& resource, const std::string& region)
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.unavailable.erase({resource, region}) != 0 ? EEconomyError::None : EEconomyError::InvalidArgument;
}

bool FEconomy::IsAllowedLocked(const std::string& resource, const FContext& context) const
{
	for (const std::string& region : {std::string(), context.region})
	{
		const auto off = mState.unavailable.find({resource, region});
		if (off != mState.unavailable.end() && mState.tick < off->second)
		{
			return false;
		}
	}
	const auto found = mState.restrictions.find(resource);
	if (found == mState.restrictions.end())
	{
		return true;
	}
	const auto allows = [](const std::vector<std::string>& list, const std::string& id)
	{
		return list.empty() || std::find(list.begin(), list.end(), id) != list.end();
	};
	const FRestriction& restriction = found->second;
	return allows(restriction.regions, context.region) && allows(restriction.factions, context.faction) &&
		allows(restriction.establishments, context.establishment);
}

bool FEconomy::IsAllowed(const std::string& resource, const FContext& context) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.resources.count(resource) != 0 && IsAllowedLocked(resource, context);
}
