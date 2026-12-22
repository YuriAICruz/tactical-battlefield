// Phase E1: resource definitions, accounts and balances. T<n> is the requirement in docs/features/38-economy-system.md.

#include <cstddef>
#include <limits>

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
constexpr int64_t kMax = std::numeric_limits<int64_t>::max();
}

ECONOMY_TEST(DefaultConfigurationTest) // T1
bool DefaultConfigurationTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	TestTrue(TEXT("No resource is built in"), economy.GetResources().empty());
	TestEqual(TEXT("Only the system accounts"), economy.GetAccounts().size(), size_t(2));
	TestEqual(TEXT("Time starts at 0"), economy.GetTick(), int64_t(0));
	TestTrue(TEXT("Empty ledger"), economy.Export().ledger.empty());
	TestTrue(TEXT("Register"), economy.RegisterResource(Resource("x")) == EEconomyError::None);
	const FResourceDef x = *economy.FindResource("x");
	TestEqual(TEXT("No decimals"), x.decimals, 0);
	TestEqual(TEXT("Minimum 0"), x.minBalance, int64_t(0));
	TestTrue(TEXT("Enabled"), x.enabled);
	return true;
}

ECONOMY_TEST(MultipleResourcesTest) // T2, T81, T93
bool MultipleResourcesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	TestEqual(TEXT("Four resources"), economy.GetResources().size(), size_t(4));
	TestTrue(TEXT("Grant"), bool(economy.Grant("player", {{"coins", 10}, {"wood", 4}})));
	TestEqual(TEXT("Coins"), economy.GetBalance("player", "coins"), int64_t(10));
	TestEqual(TEXT("Wood"), economy.GetBalance("player", "wood"), int64_t(4));
	TestEqual(TEXT("Stone"), economy.GetBalance("player", "stone"), int64_t(0));
	return true;
}

ECONOMY_TEST(RegisterResourceTest) // T3
bool RegisterResourceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	economy.CreateAccount("player", EOwnerKind::Player);
	TestTrue(TEXT("Unknown before"), economy.Grant("player", {{"iron", 1}}).error == EEconomyError::UnknownResource);
	TestTrue(TEXT("Register"), economy.RegisterResource(Resource("iron")) == EEconomyError::None);
	TestTrue(TEXT("Usable"), bool(economy.Grant("player", {{"iron", 1}})));
	for (const char* bad : {"", "@iron", "two words"})
	{
		TestTrue(TEXT("Bad id refused"), economy.RegisterResource(Resource(bad)) == EEconomyError::InvalidArgument);
	}
	FResourceDef definition = Resource("odd");
	definition.decimals = 10;
	TestTrue(TEXT("Too many decimals"), economy.RegisterResource(definition) == EEconomyError::InvalidArgument);
	definition = Resource("odd");
	definition.minBalance = 5;
	definition.maxBalance = 4;
	TestTrue(TEXT("Minimum over maximum"), economy.RegisterResource(definition) == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(DuplicateResourceRejectedTest) // T4
bool DuplicateResourceRejectedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FResourceDef first = Resource("iron");
	first.name = "Iron";
	economy.RegisterResource(first);
	FResourceDef second = Resource("iron");
	second.name = "Other";
	TestTrue(TEXT("Refused"), economy.RegisterResource(second) == EEconomyError::DuplicateId);
	TestEqual(TEXT("First kept"), economy.FindResource("iron")->name, std::string("Iron"));
	return true;
}

ECONOMY_TEST(RemoveUnusedResourceTest) // T5
bool RemoveUnusedResourceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"wood", 3}});
	economy.Consume("player", {{"wood", 3}});
	TestTrue(TEXT("Removed once nobody holds it"), economy.RemoveResource("wood") == EEconomyError::None);
	TestFalse(TEXT("Not found"), economy.FindResource("wood").has_value());
	TestTrue(TEXT("Not usable"), economy.Grant("player", {{"wood", 1}}).error == EEconomyError::ResourceRetired);
	TestTrue(TEXT("Id stays taken"), economy.RegisterResource(Resource("wood")) == EEconomyError::DuplicateId);
	TestTrue(TEXT("Cannot enable"), economy.SetResourceEnabled("wood", true) == EEconomyError::ResourceRetired);
	TestTrue(TEXT("Unknown"), economy.RemoveResource("gold") == EEconomyError::UnknownResource);
	return true;
}

ECONOMY_TEST(RemoveUsedResourceRefusedTest) // T6 (balances; schedules, loans, prices and rates add their own case)
bool RemoveUsedResourceRefusedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"wood", 1}});
	TestTrue(TEXT("Held"), economy.RemoveResource("wood") == EEconomyError::ResourceInUse);
	TestTrue(TEXT("Still usable"), bool(economy.Grant("player", {{"wood", 1}})));
	return true;
}

ECONOMY_TEST(BalancesStartAtZeroTest) // T7
bool BalancesStartAtZeroTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	TestEqual(TEXT("Zero"), economy.GetBalance("player", "coins"), int64_t(0));
	TestTrue(TEXT("Nothing held"), economy.GetBalances("player").empty());
	TestTrue(TEXT("Opening"),
		economy.CreateAccount("rich", EOwnerKind::Npc, {{"coins", 50}}) == EEconomyError::None);
	TestEqual(TEXT("Opening amount"), economy.GetBalance("rich", "coins"), int64_t(50));
	TestEqual(TEXT("From the mint"), economy.GetBalance(EconomyAccounts::kMint, "coins"), int64_t(-50));
	const FEconomyState state = economy.Export();
	TestTrue(TEXT("Recorded"), state.ledger.size() == 1 && state.ledger[0].type == ETransactionType::Opening);
	TestTrue(TEXT("A bad opening creates no account"),
		economy.CreateAccount("broken", EOwnerKind::Npc, {{"gold", 1}}) == EEconomyError::UnknownResource &&
		!economy.FindAccount("broken"));
	return true;
}

ECONOMY_TEST(NegativeOnlyWhenPermittedTest) // T8
bool NegativeOnlyWhenPermittedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	FResourceDef reputation = Resource("reputation");
	reputation.minBalance = -10;
	economy.RegisterResource(reputation);
	economy.Grant("player", {{"coins", 5}});
	TestTrue(TEXT("Refused"), economy.Consume("player", {{"coins", 6}}).error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Unchanged"), economy.GetBalance("player", "coins"), int64_t(5));
	TestTrue(TEXT("Allowed down to the minimum"), bool(economy.Consume("player", {{"reputation", 10}})));
	TestEqual(TEXT("Negative"), economy.GetBalance("player", "reputation"), int64_t(-10));
	TestTrue(TEXT("Not below"),
		economy.Consume("player", {{"reputation", 1}}).error == EEconomyError::BelowMinimum);
	return true;
}

ECONOMY_TEST(LargeBalancesTest) // T9
bool LargeBalancesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	TestTrue(TEXT("Largest amount"), bool(economy.Grant("player", {{"coins", kMax}})));
	TestEqual(TEXT("Held"), economy.GetBalance("player", "coins"), kMax);
	TestFalse(TEXT("One more is refused"), bool(economy.Grant("player", {{"coins", 1}})));
	TestEqual(TEXT("Not wrapped"), economy.GetBalance("player", "coins"), kMax);
	TestTrue(TEXT("Two parts that overflow together"),
		economy.Grant("player", {{"wood", kMax}, {"wood", kMax}}).error == EEconomyError::Overflow);
	TestTrue(TEXT("Spend it all"), bool(economy.Consume("player", {{"coins", kMax}})));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	return true;
}

ECONOMY_TEST(ResourcePrecisionTest) // T10, T87
bool ResourcePrecisionTest::RunTest(const FString& Parameters)
{
	FResourceDef whole = Resource("wood");
	FResourceDef cents = Resource("coins");
	cents.decimals = 2;
	FResourceDef fine = Resource("dust");
	fine.decimals = 9;
	TestEqual(TEXT("Cents"), FEconomy::FormatAmount(cents, 1234), std::string("12.34"));
	TestEqual(TEXT("Small"), FEconomy::FormatAmount(cents, -5), std::string("-0.05"));
	TestEqual(TEXT("Nine"), FEconomy::FormatAmount(fine, 1), std::string("0.000000001"));
	TestEqual(TEXT("Lowest"), FEconomy::FormatAmount(whole, std::numeric_limits<int64_t>::min()),
		std::string("-9223372036854775808"));
	TestTrue(TEXT("Parse"), FEconomy::ParseAmount(cents, "12.3") == std::optional<int64_t>(1230));
	TestTrue(TEXT("Parse whole"), FEconomy::ParseAmount(cents, "-7") == std::optional<int64_t>(-700));
	TestTrue(TEXT("Parse largest"),
		FEconomy::ParseAmount(whole, "9223372036854775807") == std::optional<int64_t>(kMax));
	TestFalse(TEXT("Fraction of a whole resource"), FEconomy::ParseAmount(whole, "1.5").has_value());
	for (const char* bad : {"1.234", "", "-", "1.", ".5", "1a", "99999999999999999999"})
	{
		TestFalse(TEXT("Bad text"), FEconomy::ParseAmount(cents, bad).has_value());
	}
	return true;
}

ECONOMY_TEST(NpcAccountsTest) // T75
bool NpcAccountsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	TestTrue(TEXT("Created"), economy.CreateAccount("smith", EOwnerKind::Npc) == EEconomyError::None);
	TestTrue(TEXT("Kind"), economy.FindAccount("smith")->kind == EOwnerKind::Npc);
	economy.Grant("smith", {{"coins", 5}});
	TestTrue(TEXT("Spends"), bool(economy.Consume("smith", {{"coins", 2}})));
	TestEqual(TEXT("Balance"), economy.GetBalance("smith", "coins"), int64_t(3));
	TestTrue(TEXT("Duplicate"), economy.CreateAccount("smith", EOwnerKind::Player) == EEconomyError::DuplicateId);
	TestTrue(TEXT("Clients make no system account"),
		economy.CreateAccount("s", EOwnerKind::System) == EEconomyError::InvalidArgument);
	TestTrue(TEXT("The mint is not granted to"),
		economy.Grant(EconomyAccounts::kMint, {{"coins", 1}}).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(NoSpecialResourcesTest) // X1
bool NoSpecialResourcesTest::RunTest(const FString& Parameters)
{
	for (const char* id : {"coins", "wood", "stone", "food", "reputation", "zzz"})
	{
		FEconomy economy;
		economy.RegisterResource(Resource(id));
		economy.CreateAccount("a", EOwnerKind::Player);
		TestTrue(TEXT("Grant"), bool(economy.Grant("a", {{id, 7}})));
		TestTrue(TEXT("Consume"), bool(economy.Consume("a", {{id, 3}})));
		TestEqual(TEXT("Balance"), economy.GetBalance("a", id), int64_t(4));
		TestTrue(TEXT("Same minimum"), economy.Consume("a", {{id, 5}}).error == EEconomyError::BelowMinimum);
	}
	return true;
}

ECONOMY_TEST(RegisterAtRuntimeTest) // T82, T90
bool RegisterAtRuntimeTest::RunTest(const FString& Parameters)
{
	// This test DLL is an external client: it needs nothing but the public header.
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"coins", 3}});
	TestTrue(TEXT("Later registration"), economy.RegisterResource(Resource("mod.gems")) == EEconomyError::None);
	TestTrue(TEXT("Usable"), bool(economy.Grant("player", {{"mod.gems", 2}})));
	FEconomy loaded;
	TestTrue(TEXT("Import"), loaded.Import(economy.Export()) == EEconomyError::None);
	TestTrue(TEXT("Kept"), loaded.FindResource("mod.gems").has_value());
	TestEqual(TEXT("With its balance"), loaded.GetBalance("player", "mod.gems"), int64_t(2));
	return true;
}

ECONOMY_TEST(IdIsIndependentOfNameTest) // T83
bool IdIsIndependentOfNameTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	FResourceDef a = Resource("gold_old");
	a.name = "Gold";
	FResourceDef b = Resource("gold_new");
	b.name = "Gold";
	TestTrue(TEXT("Same name twice"),
		economy.RegisterResource(a) == EEconomyError::None && economy.RegisterResource(b) == EEconomyError::None);
	economy.Grant("player", {{"gold_old", 4}});
	a.name = "Crowns";
	TestTrue(TEXT("Rename"), economy.UpdateResource(a) == EEconomyError::None);
	TestEqual(TEXT("Same balance"), economy.GetBalance("player", "gold_old"), int64_t(4));
	TestEqual(TEXT("New name"), economy.FindResource("gold_old")->name, std::string("Crowns"));
	a.decimals = 2;
	TestTrue(TEXT("Decimals are fixed once used"), economy.UpdateResource(a) == EEconomyError::ResourceInUse);
	b.decimals = 2;
	TestTrue(TEXT("Unused may change"), economy.UpdateResource(b) == EEconomyError::None);
	TestTrue(TEXT("Unknown"), economy.UpdateResource(Resource("none")) == EEconomyError::UnknownResource);
	return true;
}

ECONOMY_TEST(ResourceMetadataTest) // T84, T85
bool ResourceMetadataTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FResourceDef wheat = Resource("wheat");
	wheat.name = "Sheaf";
	wheat.pluralName = "Sheaves";
	wheat.description = "Harvested grain";
	wheat.icon = "icons/wheat";
	wheat.category = "crops";
	economy.RegisterResource(wheat);
	const FResourceDef found = *economy.FindResource("wheat");
	TestEqual(TEXT("Singular"), found.name, std::string("Sheaf"));
	TestEqual(TEXT("Plural"), found.pluralName, std::string("Sheaves"));
	TestEqual(TEXT("Description"), found.description, std::string("Harvested grain"));
	TestEqual(TEXT("Icon"), found.icon, std::string("icons/wheat"));
	TestEqual(TEXT("Category"), found.category, std::string("crops"));
	TestEqual(TEXT("One"), FEconomy::NameFor(found, 1), std::string("Sheaf"));
	TestEqual(TEXT("None"), FEconomy::NameFor(found, 0), std::string("Sheaves"));
	TestEqual(TEXT("Many"), FEconomy::NameFor(found, 2), std::string("Sheaves"));
	economy.RegisterResource(Resource("bare"));
	TestEqual(TEXT("Name defaults to the id"), economy.FindResource("bare")->pluralName, std::string("bare"));
	return true;
}

ECONOMY_TEST(ResourceKindsTest) // T86
bool ResourceKindsTest::RunTest(const FString& Parameters)
{
	for (const EResourceKind kind : {EResourceKind::Physical, EResourceKind::Abstract, EResourceKind::Collectible,
		EResourceKind::Monetary})
	{
		FEconomy economy;
		economy.RegisterResource(Resource("r", kind));
		economy.CreateAccount("a", EOwnerKind::Player);
		TestTrue(TEXT("Kind kept"), economy.FindResource("r")->kind == kind);
		TestTrue(TEXT("Same behaviour"), bool(economy.Grant("a", {{"r", 2}})) &&
			economy.Consume("a", {{"r", 3}}).error == EEconomyError::BelowMinimum);
	}
	return true;
}

ECONOMY_TEST(MinimumAndMaximumBalanceTest) // T88
bool MinimumAndMaximumBalanceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	FResourceDef morale = Resource("morale");
	morale.minBalance = 2;
	morale.maxBalance = 10;
	economy.RegisterResource(morale);
	TestTrue(TEXT("Below the minimum, an account can still gain"), bool(economy.Grant("player", {{"morale", 1}})));
	TestTrue(TEXT("Up to the maximum"), bool(economy.Grant("player", {{"morale", 9}})));
	TestTrue(TEXT("Over it"), economy.Grant("player", {{"morale", 1}}).error == EEconomyError::AboveMaximum);
	TestTrue(TEXT("Under the minimum"),
		economy.Consume("player", {{"morale", 9}}).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("To the minimum"), bool(economy.Consume("player", {{"morale", 8}})));
	TestTrue(TEXT("The opening obeys it too"),
		economy.CreateAccount("b", EOwnerKind::Player, {{"morale", 11}}) == EEconomyError::AboveMaximum);
	return true;
}

ECONOMY_TEST(EnableAndDisableTest) // T89
bool EnableAndDisableTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"wood", 3}});
	TestTrue(TEXT("Disable"), economy.SetResourceEnabled("wood", false) == EEconomyError::None);
	TestTrue(TEXT("No gain"), economy.Grant("player", {{"wood", 1}}).error == EEconomyError::ResourceDisabled);
	TestTrue(TEXT("No loss"), economy.Consume("player", {{"wood", 1}}).error == EEconomyError::ResourceDisabled);
	TestEqual(TEXT("Balance kept"), economy.GetBalance("player", "wood"), int64_t(3));
	TestTrue(TEXT("Others work"), bool(economy.Grant("player", {{"stone", 1}})));
	economy.SetResourceEnabled("wood", true);
	TestTrue(TEXT("Enabled again"), bool(economy.Consume("player", {{"wood", 1}})));
	return true;
}

ECONOMY_TEST(AccountHoldsManyResourcesTest) // T91, T92
bool AccountHoldsManyResourcesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"coins", 1}, {"wood", 2}, {"stone", 3}});
	TestEqual(TEXT("Three held"), economy.GetBalances("player").size(), size_t(3));
	TestEqual(TEXT("Never used"), economy.GetBalance("player", "food"), int64_t(0));
	TestEqual(TEXT("Unknown"), economy.GetBalance("nobody", "food"), int64_t(0));
	economy.Consume("player", {{"coins", 1}});
	TestEqual(TEXT("Zero is not listed"), economy.GetBalances("player").size(), size_t(2));
	TestTrue(TEXT("Zero or negative amounts are refused"),
		economy.Grant("player", {{"coins", 0}}).error == EEconomyError::InvalidArgument &&
		economy.Grant("player", {{"coins", -1}}).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(RequestKeyAppliesOnceTest) // review
bool RequestKeyAppliesOnceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	int notices = 0;
	economy.OnTransaction = [&notices](const FTransaction&) { ++notices; };
	const FEconomyResult first = economy.Grant("player", {{"coins", 5}}, "reward:1");
	const FEconomyResult again = economy.Grant("player", {{"coins", 5}}, "reward:1");
	TestTrue(TEXT("Both succeed"), bool(first) && bool(again));
	TestTrue(TEXT("The second is a replay"), !first.replayed && again.replayed);
	TestEqual(TEXT("Same record"), again.transactionId, first.transactionId);
	TestEqual(TEXT("Paid once"), economy.GetBalance("player", "coins"), int64_t(5));
	TestTrue(TEXT("Another amount under the same key"),
		economy.Grant("player", {{"coins", 6}}, "reward:1").error == EEconomyError::DuplicateRequest);
	TestTrue(TEXT("Another operation under the same key"),
		economy.Consume("player", {{"coins", 5}}, "reward:1").error == EEconomyError::DuplicateRequest);
	economy.Consume("player", {{"coins", 99}});
	TestEqual(TEXT("A notice for the one movement only"), notices, 1);
	FEconomy loaded;
	loaded.Import(economy.Export());
	TestTrue(TEXT("Still a replay after a load"), loaded.Grant("player", {{"coins", 5}}, "reward:1").replayed);
	TestEqual(TEXT("Not paid again"), loaded.GetBalance("player", "coins"), int64_t(5));
	return true;
}

ECONOMY_TEST(ExportImportAndBadInputTest) // review
bool ExportImportAndBadInputTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"coins", 5}}, "k");
	FEconomyState state = economy.Export();
	TestTrue(TEXT("Record kept"), state.ledger.size() == 1 && state.ledger[0].requestKey == "k" &&
		state.ledger[0].postings.size() == 2);
	state.ledger[0].id = 7;
	FEconomy loaded;
	loaded.RegisterResource(Resource("mine"));
	TestTrue(TEXT("Bad ids refused"), loaded.Import(state) == EEconomyError::CorruptData);
	TestTrue(TEXT("Nothing replaced"), loaded.FindResource("mine").has_value() && loaded.Export().ledger.empty());
	TestTrue(TEXT("Empty list"), economy.Grant("player", {}).error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Unknown account"), economy.Grant("nobody", {{"coins", 1}}).error == EEconomyError::UnknownAccount);
	TestTrue(TEXT("System account"),
		economy.Consume(EconomyAccounts::kSink, {{"coins", 1}}).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(UpdateKeepsDisabledTest) // review
bool UpdateKeepsDisabledTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.SetResourceEnabled("wood", false);
	FResourceDef wood = *economy.FindResource("wood");
	wood.enabled = true;
	wood.name = "Timber";
	TestTrue(TEXT("Update"), economy.UpdateResource(wood) == EEconomyError::None);
	TestFalse(TEXT("Still disabled"), economy.FindResource("wood")->enabled);
	return true;
}

ECONOMY_TEST(AddingWoodKeepsStoneTest) // T94, T95
bool AddingWoodKeepsStoneTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.Grant("player", {{"stone", 5}, {"coins", 9}, {"food", 4}});
	economy.Grant("player", {{"wood", 3}});
	TestEqual(TEXT("Stone"), economy.GetBalance("player", "stone"), int64_t(5));
	economy.Consume("player", {{"coins", 4}});
	TestEqual(TEXT("Food"), economy.GetBalance("player", "food"), int64_t(4));
	TestEqual(TEXT("Coins"), economy.GetBalance("player", "coins"), int64_t(5));
	return true;
}
