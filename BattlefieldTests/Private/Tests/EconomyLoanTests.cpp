// Phase E6: loans, interest and penalties.

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
/** Setup plus a bank holding 10,000 coins. */
void Bank(FEconomy& economy)
{
	Setup(economy);
	economy.CreateAccount("bank", EOwnerKind::Establishment, {{"coins", 10000}});
}

FLoan Lend(int64_t principal = 1000, int32_t rateBp = 1000, int32_t payments = 2)
{
	FLoan loan;
	loan.id = "loan";
	loan.lender = "bank";
	loan.borrower = "player";
	loan.resource = "coins";
	loan.principal = principal;
	loan.rateBp = rateBp;
	loan.period = 10;
	loan.payments = payments;
	return loan;
}

int64_t Owed(const FEconomy& economy)
{
	const FLoan loan = *economy.FindLoan("loan");
	return loan.outstanding + loan.interest + loan.penalty;
}
}

ECONOMY_TEST(CreateLoanTest) // T60
bool CreateLoanTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	TestTrue(TEXT("More than the bank has"),
		economy.CreateLoan(Lend(10001)).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("No loan then"), !economy.FindLoan("loan"));
	FStorage bag = *economy.FindStorage("player");
	bag.maxByResource["coins"] = 500;
	bag.overflow = EOverflowPolicy::Partial;
	economy.UpdateStorage(bag);
	TestTrue(TEXT("All or nothing"), economy.CreateLoan(Lend()).error == EEconomyError::OverCapacity);
	bag.maxByResource.clear();
	economy.UpdateStorage(bag);
	TestTrue(TEXT("Issued"), bool(economy.CreateLoan(Lend())));
	TestTrue(TEXT("Principal moved"),
		economy.GetBalance("player", "coins") == 1000 && economy.GetBalance("bank", "coins") == 9000);
	const FLoan loan = *economy.FindLoan("loan");
	TestTrue(TEXT("Terms"), loan.outstanding == 1000 && loan.rateBp == 1000 && loan.next == 10);
	TestTrue(TEXT("In use"), economy.RemoveResource("coins") == EEconomyError::ResourceInUse);
	FLoan self = Lend();
	self.id = "self";
	self.lender = "player";
	TestTrue(TEXT("To itself"), economy.CreateLoan(self).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(RepaymentReducesDebtTest) // T61
bool RepaymentReducesDebtTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	FLoan terms = Lend();
	terms.penaltyFlat = 7;
	economy.CreateLoan(terms);
	economy.Grant("player", {{"coins", 1000}});
	economy.AdvanceTo(20); // two periods of interest and one penalty
	FLoan loan = *economy.FindLoan("loan");
	TestTrue(TEXT("Owed"), loan.interest == 200 && loan.penalty == 7 && loan.outstanding == 1000);
	TestTrue(TEXT("Pay 100"), bool(economy.Repay("loan", 100)));
	loan = *economy.FindLoan("loan");
	TestTrue(TEXT("Penalty, then interest"), loan.penalty == 0 && loan.interest == 107 && loan.outstanding == 1000);
	economy.Repay("loan", 307);
	TestEqual(TEXT("Then principal"), economy.FindLoan("loan")->outstanding, int64_t(800));
	TestTrue(TEXT("Overpayment"), economy.Repay("loan", 801).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("The rest"), bool(economy.Repay("loan", 800)));
	TestEqual(TEXT("Closed"), Owed(economy), int64_t(0));
	economy.AdvanceTo(100);
	TestEqual(TEXT("Stays closed"), Owed(economy), int64_t(0));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	return true;
}

ECONOMY_TEST(RepaymentIsWholeTest) // T61, review
bool RepaymentIsWholeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	economy.CreateLoan(Lend());
	FStorage vault = *economy.FindStorage("bank");
	vault.maxByResource["coins"] = 9300;
	vault.overflow = EOverflowPolicy::Discard;
	economy.UpdateStorage(vault);
	TestTrue(TEXT("Does not fit"), economy.Repay("loan", 500).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Nothing taken or paid off"),
		economy.GetBalance("player", "coins") == 1000 && Owed(economy) == 1000);
	TestTrue(TEXT("What fits"), bool(economy.Repay("loan", 300)) && Owed(economy) == 700);
	FEconomyState state = economy.Export();
	state.loans["loan"].rateBp = -1;
	FEconomy target;
	TestTrue(TEXT("Bad terms are refused"), target.Import(state) == EEconomyError::CorruptData);
	return true;
}

ECONOMY_TEST(InterestFollowsRateTest) // T62
bool InterestFollowsRateTest::RunTest(const FString& Parameters)
{
	const auto after = [](bool compound, int32_t rateBp, int64_t principal, int64_t tick)
	{
		FEconomy economy;
		Bank(economy);
		FLoan terms = Lend(principal, rateBp);
		terms.compound = compound;
		economy.CreateLoan(terms);
		economy.AdvanceTo(tick);
		return economy.FindLoan("loan")->interest;
	};
	TestEqual(TEXT("Not before the period ends"), after(false, 1000, 1000, 9), int64_t(0));
	TestEqual(TEXT("Simple"), after(false, 1000, 1000, 30), int64_t(300));
	TestEqual(TEXT("Compound"), after(true, 1000, 1000, 30), int64_t(331));
	TestEqual(TEXT("Rounded up"), after(false, 1, 15, 10), int64_t(1));
	TestEqual(TEXT("No interest"), after(true, 0, 1000, 50), int64_t(0));
	return true;
}

ECONOMY_TEST(OverdueLoanPenaltyTest) // T63
bool OverdueLoanPenaltyTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	FLoan terms = Lend(1000, 0, 4);
	terms.penaltyFlat = 5;
	terms.penaltyBp = 1000;
	economy.CreateLoan(terms);
	economy.AdvanceTo(10);
	TestEqual(TEXT("Nothing late at the first end"), economy.FindLoan("loan")->penalty, int64_t(0));
	economy.AdvanceTo(20);
	TestEqual(TEXT("250 short: 5 + 25"), economy.FindLoan("loan")->penalty, int64_t(30));
	economy.AdvanceTo(20);
	TestEqual(TEXT("Once"), economy.FindLoan("loan")->penalty, int64_t(30));
	economy.Repay("loan", 530); // the penalty and two installments
	economy.AdvanceTo(30);
	TestEqual(TEXT("Paid up: no new penalty"), economy.FindLoan("loan")->penalty, int64_t(0));
	economy.AdvanceTo(50);
	TestTrue(TEXT("Late again, once per period"), economy.FindLoan("loan")->penalty == 30 + 55);
	return true;
}

ECONOMY_TEST(DebtIsNotDuplicatedTest) // T64
bool DebtIsNotDuplicatedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	TestTrue(TEXT("Issue"), bool(economy.CreateLoan(Lend(), "l1")));
	TestTrue(TEXT("Repeat"), economy.CreateLoan(Lend(), "l1").replayed);
	TestTrue(TEXT("Same id"), economy.CreateLoan(Lend(), "l2").error == EEconomyError::DuplicateId);
	TestEqual(TEXT("Lent once"), economy.GetBalance("player", "coins"), int64_t(1000));
	economy.AdvanceTo(10);
	economy.AdvanceTo(10);
	TestEqual(TEXT("Interest once"), Owed(economy), int64_t(1100));
	economy.Grant("player", {{"coins", 100}});
	TestTrue(TEXT("Repay"), bool(economy.Repay("loan", 1100, "r1")));
	TestTrue(TEXT("Repeat after it is paid off"), economy.Repay("loan", 1100, "r1").replayed);
	TestTrue(TEXT("Same key, other amount"),
		economy.Repay("loan", 1, "r1").error == EEconomyError::DuplicateRequest);
	TestEqual(TEXT("Paid once"), economy.GetBalance("player", "coins"), int64_t(0));
	FEconomy loaded;
	loaded.Import(economy.Export());
	TestTrue(TEXT("Still a repeat after a load"), loaded.Repay("loan", 1100, "r1").replayed);
	return true;
}

ECONOMY_TEST(LoanOfAnUnknownResourceTest) // review
bool LoanOfAnUnknownResourceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Bank(economy);
	FLoan loan = Lend();
	loan.resource = "gems";
	TestTrue(TEXT("Refused"), economy.CreateLoan(loan).error == EEconomyError::UnknownResource);
	TestTrue(TEXT("No loan"), !economy.FindLoan("loan"));
	return true;
}
