// Loans: issue, accrual at each period's end and repayment.

#include "Economy/Economy.h"

#include <algorithm>

#include "Economy/Math.h"
#include "Economy/Util.h"

namespace
{
int64_t Rate(int64_t amount, int32_t bp) // at most `amount`, so it fits
{
	return EconomyMath::MulDiv(amount, bp, EconomyMath::kBasisPoints, true).value_or(amount);
}

int64_t Owed(const FLoan& loan)
{
	return EconomyUtil::AddSaturated(EconomyUtil::AddSaturated(loan.outstanding, loan.interest), loan.penalty);
}
}

FEconomyResult FEconomy::CreateLoan(const FLoan& loan, const std::string& requestKey)
{
	if (!EconomyUtil::IsValidId(loan.id) || loan.principal <= 0 || loan.rateBp < 0 ||
		loan.rateBp > EconomyMath::kBasisPoints || loan.period <= 0 || loan.payments < 1 || loan.penaltyFlat < 0 ||
		loan.penaltyBp < 0 || loan.penaltyBp > EconomyMath::kBasisPoints || EconomyUtil::IsSystemId(loan.lender) ||
		EconomyUtil::IsSystemId(loan.borrower))
	{
		return {EEconomyError::InvalidArgument};
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		const auto used = requestKey.empty() ? mRequests.end() : mRequests.find(requestKey);
		if (used == mRequests.end() && mState.loans.count(loan.id) != 0)
		{
			return {EEconomyError::DuplicateId};
		}
		if (used == mRequests.end() && mState.resources.count(loan.resource) == 0)
		{
			return {EEconomyError::UnknownResource};
		}
		const auto lender = mState.storages.find(loan.lender);
		const auto borrower = mState.storages.find(loan.borrower);
		if (lender != mState.storages.end() && borrower != mState.storages.end())
		{
			if (lender->second.account == borrower->second.account)
			{
				return {EEconomyError::InvalidArgument};
			}
			// All or nothing, whatever the borrower's overflow policy.
			if (used == mRequests.end() && RoomLocked(loan.borrower, loan.resource, {}) < loan.principal)
			{
				return {EEconomyError::OverCapacity};
			}
		}
		result = MoveLocked(ETransactionType::LoanIssue, loan.lender, loan.borrower,
			{{loan.resource, loan.principal}}, requestKey, loan.id);
		if (result && !result.replayed)
		{
			FLoan added = loan;
			added.outstanding = loan.principal;
			added.interest = added.penalty = added.repaid = added.accrued = added.periods = 0;
			added.next = EconomyUtil::AddSaturated(mState.tick, loan.period);
			added.order = ++mState.nextScheduleOrder;
			mState.loans[added.id] = added;
		}
	}
	Notify(result);
	return result;
}

FEconomyResult FEconomy::Repay(const std::string& loanId, int64_t amount, const std::string& requestKey)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		// A repeat must be recognised before anything about what is still owed.
		const auto used = requestKey.empty() ? mRequests.end() : mRequests.find(requestKey);
		if (used != mRequests.end())
		{
			const FTransaction& first = mState.ledger[static_cast<size_t>(used->second - 1)];
			if (first.type == ETransactionType::LoanRepayment && first.item == loanId && !first.postings.empty() &&
				first.postings[0].amount == -amount)
			{
				return {EEconomyError::None, first.id, true};
			}
			return {EEconomyError::DuplicateRequest};
		}
		const auto found = mState.loans.find(loanId);
		if (found == mState.loans.end() || amount <= 0)
		{
			return {EEconomyError::InvalidArgument};
		}
		FLoan& loan = found->second;
		if (amount > Owed(loan))
		{
			return {EEconomyError::NotAllowed};
		}
		// All or nothing, whatever the lender's overflow policy: what leaves the borrower is what is paid off.
		if (RoomLocked(loan.lender, loan.resource, {}) < amount)
		{
			return {EEconomyError::OverCapacity};
		}
		result = MoveLocked(ETransactionType::LoanRepayment, loan.borrower, loan.lender, {{loan.resource, amount}},
			requestKey, loanId);
		if (result)
		{
			int64_t left = amount;
			const auto pay = [&left](int64_t& due)
			{
				const int64_t part = std::min(left, due);
				due -= part;
				left -= part;
				return part;
			};
			pay(loan.penalty);
			loan.repaid = EconomyUtil::AddSaturated(loan.repaid, pay(loan.interest));
			loan.repaid = EconomyUtil::AddSaturated(loan.repaid, pay(loan.outstanding));
		}
	}
	Notify(result);
	return result;
}

std::optional<FLoan> FEconomy::FindLoan(const std::string& id) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.loans.find(id);
	if (found == mState.loans.end())
	{
		return std::nullopt;
	}
	return found->second;
}

void FEconomy::AccrueLocked(FLoan& loan)
{
	// Installments: the principal in equal parts, rounded up, plus the interest charged up to the last period.
	const int64_t part = loan.principal / loan.payments + (loan.principal % loan.payments != 0 ? 1 : 0);
	const int64_t parts = std::min<int64_t>(loan.periods, loan.payments);
	const int64_t scheduled = std::min(loan.principal, EconomyUtil::MulSaturated(part, parts));
	const int64_t required = EconomyUtil::AddSaturated(scheduled, loan.accrued);
	if (loan.periods > 0 && loan.repaid < required && Owed(loan) > 0)
	{
		const int64_t shortfall = required - loan.repaid;
		loan.penalty = EconomyUtil::AddSaturated(loan.penalty,
			EconomyUtil::AddSaturated(loan.penaltyFlat, Rate(shortfall, loan.penaltyBp)));
	}
	const int64_t base =
		loan.compound ? EconomyUtil::AddSaturated(loan.outstanding, loan.interest) : loan.outstanding;
	const int64_t interest = Rate(base, loan.rateBp);
	loan.interest = EconomyUtil::AddSaturated(loan.interest, interest);
	loan.accrued = EconomyUtil::AddSaturated(loan.accrued, interest);
	++loan.periods;
}
