// Phase E7: records out and in, damage detection and volume.

#include <algorithm>
#include <chrono>

#include "Economy/Rows.h"
#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
/** An economy with a bit of everything that is kept. */
void Busy(FEconomy& economy)
{
	Setup(economy);
	economy.CreateAccount("bank", EOwnerKind::Establishment, {{"coins", 10000}, {"wood", 50}});
	economy.Grant("player", {{"coins", 500}}, "start");
	FLoan loan;
	loan.id = "loan";
	loan.lender = "bank";
	loan.borrower = "player";
	loan.resource = "coins";
	loan.principal = 100;
	loan.rateBp = 500;
	loan.period = 5;
	economy.CreateLoan(loan);
	FSchedule wage;
	wage.id = "wage";
	wage.from = "bank";
	wage.to = "player";
	wage.resource = "coins";
	wage.amount = 3;
	wage.next = 2;
	wage.every = 2;
	economy.AddSchedule(wage);
	FPrice price;
	price.merchant = "bank";
	price.item = "wood";
	price.buy = {{"coins", 4}};
	price.stepBp = 100;
	economy.SetPrice(price);
	economy.Purchase("player", "bank", "wood", 3);
	economy.AdvanceTo(9);
}

bool SameBalances(const FEconomy& a, const FEconomy& b)
{
	return a.Export().balances == b.Export().balances;
}
}

ECONOMY_TEST(SurvivesRestartTest) // T77
bool SurvivesRestartTest::RunTest(const FString& Parameters)
{
	FEconomyState saved;
	size_t records = 0;
	int64_t interest = 0;
	{
		FEconomy economy;
		Busy(economy);
		saved = economy.Export();
		records = economy.GetHistory().size();
		interest = economy.FindLoan("loan")->interest;
	}
	FEconomy loaded;
	TestTrue(TEXT("Loads"), loaded.Import(saved) == EEconomyError::None);
	TestEqual(TEXT("Records"), loaded.GetHistory().size(), records);
	TestTrue(TEXT("Balances"), loaded.Export().balances == saved.balances);
	TestEqual(TEXT("Loan"), loaded.FindLoan("loan")->interest, interest);
	TestTrue(TEXT("Keys"), loaded.Grant("player", {{"coins", 500}}, "start").replayed);
	const int64_t before = loaded.GetBalance("player", "coins");
	loaded.AdvanceTo(10);
	TestEqual(TEXT("Schedules go on"), loaded.GetBalance("player", "coins"), before + 3);
	TestEqual(TEXT("Demand"), loaded.QuotePurchase("player", "bank", "wood", 1).price[0].amount, int64_t(5));
	return true;
}

ECONOMY_TEST(CorruptDataDetectedTest) // T78
bool CorruptDataDetectedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Busy(economy);
	const FEconomyState good = economy.Export();
	FEconomy target;
	Setup(target);
	target.Grant("player", {{"coins", 1}});
	const auto refused = [this, &good, &target](const char* what, const std::function<void(FEconomyState&)>& damage)
	{
		FEconomyState state = good;
		damage(state);
		TestTrue(what, target.Import(state) == EEconomyError::CorruptData);
	};
	refused(TEXT("A missing record"), [](FEconomyState& s) { s.ledger.erase(s.ledger.begin() + 1); });
	refused(TEXT("A missing last record"), [](FEconomyState& s) { s.ledger.pop_back(); });
	refused(TEXT("A changed amount"), [](FEconomyState& s)
	{
		s.ledger[0].postings[0].amount -= 1;
		s.ledger[0].postings[1].amount += 1;
	});
	refused(TEXT("A changed reason"), [](FEconomyState& s) { s.ledger[0].reason = "x"; });
	refused(TEXT("A changed balance"), [](FEconomyState& s) { s.balances[{"player", "coins"}] += 1; });
	refused(TEXT("A missing balance"), [](FEconomyState& s) { s.balances.erase({"player", "coins"}); });
	refused(TEXT("A sum that is not 0"), [](FEconomyState& s) { s.balances[{"player", "stone"}] = 5; });
	refused(TEXT("An unknown version"), [](FEconomyState& s) { s.version = 2; });
	refused(TEXT("A missing resource"), [](FEconomyState& s) { s.resources.erase("wood"); });
	refused(TEXT("A missing account"), [](FEconomyState& s) { s.accounts.erase("bank"); });
	refused(TEXT("A missing storage"), [](FEconomyState& s) { s.storages.erase("player"); });
	refused(TEXT("An unfair rate"), [](FEconomyState& s)
	{
		s.conversions[{"coins", "wood"}] = {"coins", "wood", 2, 1};
	});
	refused(TEXT("A loan of nothing"), [](FEconomyState& s) { s.loans["loan"].lender = "ghost"; });
	TestEqual(TEXT("Untouched"), target.GetBalance("player", "coins"), int64_t(1));
	TestTrue(TEXT("The good one loads"), target.Import(good) == EEconomyError::None);
	return true;
}

ECONOMY_TEST(ExportOfTheNewRecordsTest) // decision 14
bool ExportOfTheNewRecordsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Busy(economy);
	const FEconomyState whole = economy.Export();
	const int64_t last = whole.ledger.back().id;
	const FEconomyState part = economy.Export(last - 2);
	TestTrue(TEXT("Only the newer records"), part.ledger.size() == 2 && part.ledger.front().id == last - 1 &&
		part.ledger.back().id == last);
	TestTrue(TEXT("Everything else"), part.balances == whole.balances && part.tick == whole.tick &&
		part.loans.size() == whole.loans.size() && part.schedules.size() == whole.schedules.size() &&
		part.marketSeed == whole.marketSeed);
	TestTrue(TEXT("Nothing newer"), economy.Export(last).ledger.empty() && economy.Export(last + 5).ledger.empty());
	TestEqual(TEXT("From the start"), economy.Export(-1).ledger.size(), whole.ledger.size());
	const std::vector<FEconomyRow> fromPart = EconomyRows::Write(part, last - 2);
	const std::vector<FEconomyRow> fromWhole = EconomyRows::Write(whole, last - 2);
	bool same = fromPart.size() == fromWhole.size();
	for (size_t i = 0; same && i < fromPart.size(); ++i)
	{
		same = fromPart[i].key == fromWhole[i].key && fromPart[i].data == fromWhole[i].data;
	}
	TestTrue(TEXT("The same rows"), same);
	FEconomy target;
	TestTrue(TEXT("A part does not load"), target.Import(part) == EEconomyError::CorruptData);
	return true;
}

ECONOMY_TEST(RowsRoundTripTest) // T77 as rows, for a store
bool RowsRoundTripTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Busy(economy);
	FResourceDef odd = Resource("odd");
	odd.name = "a|b:c 12:\n";
	economy.RegisterResource(odd);
	economy.SetRestriction("odd", {{"north"}, {}, {}});
	economy.SetUnavailable("odd", "", 50);
	economy.SetTax(ETransactionType::Purchase, {100, "bank"});
	FStorage chest;
	chest.id = "chest";
	chest.account = "player";
	chest.maxByResource["wood"] = 4;
	economy.CreateStorage(chest);
	std::vector<FEconomyRow> rows = EconomyRows::Write(economy.Export());
	std::reverse(rows.begin(), rows.end()); // a store gives no order
	const std::optional<FEconomyState> read = EconomyRows::Read(rows);
	TestTrue(TEXT("Read"), read.has_value());
	FEconomy loaded;
	TestTrue(TEXT("Consistent"), loaded.Import(*read) == EEconomyError::None);
	const std::vector<FEconomyRow> again = EconomyRows::Write(loaded.Export());
	std::reverse(rows.begin(), rows.end());
	bool same = again.size() == rows.size();
	for (size_t i = 0; same && i < rows.size(); ++i)
	{
		same = again[i].kind == rows[i].kind && again[i].key == rows[i].key && again[i].data == rows[i].data;
	}
	TestTrue(TEXT("Nothing lost"), same);
	const int64_t records = static_cast<int64_t>(economy.GetHistory().size());
	TestEqual(TEXT("Only new ledger rows"),
		rows.size() - EconomyRows::Write(economy.Export(), records - 2).size(), static_cast<size_t>(records - 2));
	for (const std::string& bad : {std::string(), std::string("x"), std::string("999:1"), rows[0].data + "1:0"})
	{
		std::vector<FEconomyRow> damaged = rows;
		damaged.back().data = bad;
		TestTrue(TEXT("Damaged row"), !EconomyRows::Read(damaged));
	}
	TestTrue(TEXT("Unknown kind"), !EconomyRows::Read({{"nonsense", "a", "1:1"}}));
	return true;
}

ECONOMY_TEST(LargeVolumeTest) // T79
bool LargeVolumeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	for (int i = 0; i < 100; ++i)
	{
		economy.CreateAccount("npc" + std::to_string(i), EOwnerKind::Npc, {{"coins", 1000000}});
	}
	economy.SetLimits("npc0", {{"coins", 1000000, 1000000000, 1000000}});
	const auto run = [&economy](int count)
	{
		const auto start = std::chrono::steady_clock::now();
		for (int i = 0; i < count; ++i)
		{
			economy.Transfer("npc" + std::to_string(i % 100), "npc" + std::to_string((i + 7) % 100), {{"coins", 1}},
				{});
		}
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
	};
	const double first = run(10000);
	run(80000);
	const double last = run(10000);
	TestEqual(TEXT("All recorded"), economy.GetHistory().size(), size_t(100100));
	TestTrue(TEXT("Does not slow down"), last <= std::max(first * 3.0, 0.5));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	return true;
}

ECONOMY_TEST(SaveLoadCyclesTest) // T80
bool SaveLoadCyclesTest::RunTest(const FString& Parameters)
{
	FEconomy straight;
	Busy(straight);
	FEconomy first;
	Busy(first);
	FEconomyState saved = first.Export();
	for (int i = 0; i < 100; ++i)
	{
		const auto act = [i](FEconomy& economy)
		{
			economy.AdvanceTo(10 + i);
			economy.Purchase("player", "bank", "wood", 1, "buy:" + std::to_string(i));
			economy.Sell("player", "bank", "wood", 1);
		};
		FEconomy cycle;
		if (cycle.Import(saved) != EEconomyError::None)
		{
			TestTrue(TEXT("Every cycle loads"), false);
			break;
		}
		act(cycle);
		act(straight);
		saved = cycle.Export();
	}
	FEconomy last;
	last.Import(saved);
	TestTrue(TEXT("Same balances"), SameBalances(last, straight));
	TestEqual(TEXT("Same records"), last.GetHistory().size(), straight.GetHistory().size());
	TestEqual(TEXT("Same chain"), last.GetHistory().back().hash, straight.GetHistory().back().hash);
	return true;
}
