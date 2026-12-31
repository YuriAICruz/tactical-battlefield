// Phase E4: merchants, purchases, sales, refunds and market prices.

#include <thread>

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
/** A smith selling swords (10 coins, buying at 4) with 20 in stock and 100 coins; the player has 100 coins. */
void Shop(FEconomy& economy, FPrice* out = nullptr)
{
	Setup(economy);
	economy.RegisterResource(Resource("sword"));
	economy.CreateAccount("smith", EOwnerKind::Merchant, {{"sword", 20}, {"coins", 100}});
	economy.CreateAccount("tax", EOwnerKind::Establishment);
	economy.Grant("player", {{"coins", 100}});
	FPrice price;
	price.merchant = "smith";
	price.item = "sword";
	price.buy = {{"coins", 10}};
	price.sell = {{"coins", 4}};
	economy.SetPrice(price);
	if (out != nullptr)
	{
		*out = price;
	}
}

FDiscount Discount(const std::string& id, int32_t percentBp, int64_t amount = 0)
{
	FDiscount discount;
	discount.id = id;
	discount.percentBp = percentBp;
	discount.resource = "coins";
	discount.amount = amount;
	return discount;
}

int64_t Cost(const FEconomy& economy, int64_t quantity = 1)
{
	const FPriceQuote quote = economy.QuotePurchase("player", "smith", "sword", quantity);
	return quote.price.empty() ? -1 : quote.price[0].amount;
}

int64_t Held(const FEconomy& economy, const std::string& account, const std::string& resource = "coins")
{
	return economy.GetBalance(account, resource);
}
}

ECONOMY_TEST(PurchaseSucceedsTest) // T21, T23
bool PurchaseSucceedsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	const FEconomyResult result = economy.Purchase("player", "smith", "sword", 3);
	TestTrue(TEXT("Bought"), bool(result));
	TestEqual(TEXT("Price times quantity"), Held(economy, "player"), int64_t(70));
	TestEqual(TEXT("Merchant paid"), Held(economy, "smith"), int64_t(130));
	TestTrue(TEXT("Goods moved"), Held(economy, "player", "sword") == 3 && Held(economy, "smith", "sword") == 17);
	const FTransaction record = economy.GetHistory().back();
	TestTrue(TEXT("Record"), record.type == ETransactionType::Purchase && record.merchant == "smith" &&
		record.item == "sword" && record.quantity == 3);
	return true;
}

ECONOMY_TEST(PurchaseInsufficientFundsTest) // T22
bool PurchaseInsufficientFundsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	TestTrue(TEXT("Money"),
		economy.Purchase("player", "smith", "sword", 11).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Nothing changed"), Held(economy, "player") == 100 && Held(economy, "smith", "sword") == 20 &&
		Held(economy, "player", "sword") == 0);
	economy.Grant("player", {{"coins", 1000}});
	TestTrue(TEXT("Stock"), economy.Purchase("player", "smith", "sword", 21).error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Still no charge"), Held(economy, "player"), int64_t(1100));
	TestTrue(TEXT("Bad quantity"),
		economy.Purchase("player", "smith", "sword", 0).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(PurchaseTaxTest) // T24, T32
bool PurchaseTaxTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	TestTrue(TEXT("Set"), economy.SetTax(ETransactionType::Purchase, {1500, "tax"}) == EEconomyError::None);
	TestTrue(TEXT("Only trades"),
		economy.SetTax(ETransactionType::Transfer, {1, "tax"}) == EEconomyError::InvalidArgument);
	economy.Purchase("player", "smith", "sword", 1);
	TestEqual(TEXT("10 + 2 (1.5 up)"), Held(economy, "player"), int64_t(88));
	TestEqual(TEXT("Revenue net of tax"), Held(economy, "smith"), int64_t(110));
	TestEqual(TEXT("Tax"), Held(economy, "tax"), int64_t(2));
	economy.SetTax(ETransactionType::Sale, {2500, "tax"});
	economy.Sell("player", "smith", "sword", 1);
	TestEqual(TEXT("4 minus 1"), Held(economy, "player"), int64_t(91));
	TestEqual(TEXT("Sale tax"), Held(economy, "tax"), int64_t(3));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	return true;
}

ECONOMY_TEST(DiscountsTest) // T25, T26, T27
bool DiscountsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	economy.SetDiscount(Discount("half", 5000));
	TestEqual(TEXT("Percent"), Cost(economy), int64_t(5));
	economy.SetDiscount(Discount("half", 3333));
	TestEqual(TEXT("Rounded in the shop's favour"), Cost(economy), int64_t(7));
	economy.SetDiscount(Discount("half", 0));
	TestEqual(TEXT("0%"), Cost(economy), int64_t(10));
	economy.SetDiscount(Discount("half", 10000));
	TestEqual(TEXT("100%, held at what the smith pays"), Cost(economy), int64_t(4));
	economy.RemoveDiscount("half");
	economy.SetDiscount(Discount("coupon", 0, 3));
	TestEqual(TEXT("Fixed"), Cost(economy, 2), int64_t(17));
	economy.SetDiscount(Discount("coupon", 0, 99));
	TestEqual(TEXT("Never below what the smith pays"), Cost(economy), int64_t(4));
	FDiscount other = Discount("coupon", 0, 3);
	other.customer = "someone";
	economy.SetDiscount(other);
	TestEqual(TEXT("Not this customer"), Cost(economy), int64_t(10));
	other.customer = "player";
	other.fromTick = 5;
	economy.SetDiscount(other);
	TestEqual(TEXT("Not yet"), Cost(economy), int64_t(10));
	economy.AdvanceTo(5);
	TestTrue(TEXT("Charged"), bool(economy.Purchase("player", "smith", "sword", 1)));
	TestEqual(TEXT("Discounted"), Held(economy, "player"), int64_t(93));
	return true;
}

ECONOMY_TEST(DiscountRespectsMinimumTest) // T28, T38
bool DiscountRespectsMinimumTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FPrice price;
	Shop(economy, &price);
	price.buy = {{"coins", 10, 6, 12}};
	price.stepBp = 1000;
	economy.SetPrice(price);
	economy.SetDiscount(Discount("a", 5000));
	economy.SetDiscount(Discount("b", 0, 4));
	TestEqual(TEXT("Stacked, held at the minimum"), Cost(economy, 3), int64_t(18));
	economy.RemoveDiscount("a");
	economy.RemoveDiscount("b");
	economy.Purchase("player", "smith", "sword", 5);
	TestEqual(TEXT("Held at the maximum"), Cost(economy), int64_t(12));
	for (int i = 0; i < 12; ++i)
	{
		economy.Sell("player", "smith", "sword", 1);
		economy.Grant("player", {{"sword", 1}});
	}
	TestEqual(TEXT("Held at the minimum"), Cost(economy), int64_t(6));
	return true;
}

ECONOMY_TEST(DiscountNeverBeatsTheBuyBackTest) // decision 13
bool DiscountNeverBeatsTheBuyBackTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FPrice price;
	Shop(economy, &price);
	economy.SetDiscount(Discount("free", 10000));
	TestEqual(TEXT("Held at what the smith pays"), Cost(economy), int64_t(4));
	TestEqual(TEXT("For several"), Cost(economy, 3), int64_t(12));

	price.buy = {{"coins", 10}};
	price.sell = {{"coins", 8}};
	price.stepBp = 1000;
	economy.SetPrice(price);
	TestEqual(TEXT("Each step: 8 + 8 + 9"), Cost(economy, 3), int64_t(25));
	TestTrue(TEXT("Bought"), bool(economy.Purchase("player", "smith", "sword", 3)));
	TestTrue(TEXT("Sold back"), bool(economy.Sell("player", "smith", "sword", 3)));
	TestEqual(TEXT("Nothing gained"), Held(economy, "player"), int64_t(100));

	price.sell.clear();
	price.stepBp = 0;
	economy.SetPrice(price);
	TestEqual(TEXT("Nothing is bought back, so free"), Cost(economy), int64_t(0));
	return true;
}

ECONOMY_TEST(RefundRestoresAmountTest) // T29
bool RefundRestoresAmountTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	economy.SetTax(ETransactionType::Purchase, {1500, "tax"});
	FFeeRule fee;
	fee.type = ETransactionType::Purchase;
	fee.resource = "coins";
	fee.flat = 2;
	economy.SetFee(fee);
	const int64_t id = economy.Purchase("player", "smith", "sword", 3).transactionId;
	TestEqual(TEXT("30 + 5 tax + 2 fee"), Held(economy, "player"), int64_t(63));
	TestTrue(TEXT("Partial"), bool(economy.Refund(id, 1)));
	TestEqual(TEXT("One sword back"), Held(economy, "player", "sword"), int64_t(2));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	TestTrue(TEXT("Too many"), economy.Refund(id, 3).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("The rest"), bool(economy.Refund(id, 2)));
	TestTrue(TEXT("Everything restored"), Held(economy, "player") == 100 && Held(economy, "smith") == 100 &&
		Held(economy, "tax") == 0 && Held(economy, "smith", "sword") == 20);
	TestTrue(TEXT("No second full refund"), economy.Refund(id, 1).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Only purchases"), economy.Refund(1, 1).error == EEconomyError::NotAllowed);
	const int64_t again = economy.Purchase("player", "smith", "sword", 1).transactionId;
	economy.Consume("smith", {{"coins", Held(economy, "smith")}});
	TestTrue(TEXT("Merchant cannot pay"), economy.Refund(again, 1).error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Item kept"), Held(economy, "player", "sword"), int64_t(1));
	return true;
}

ECONOMY_TEST(DuplicatePurchaseChargesOnceTest) // T30
bool DuplicatePurchaseChargesOnceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	FEconomyResult results[2];
	std::thread first([&] { results[0] = economy.Purchase("player", "smith", "sword", 1, "buy:1"); });
	std::thread second([&] { results[1] = economy.Purchase("player", "smith", "sword", 1, "buy:1"); });
	first.join();
	second.join();
	TestTrue(TEXT("Both succeed"), bool(results[0]) && bool(results[1]));
	TestTrue(TEXT("One is a replay"), results[0].replayed != results[1].replayed);
	TestEqual(TEXT("Charged once"), Held(economy, "player"), int64_t(90));
	TestTrue(TEXT("Same key, other request"),
		economy.Purchase("player", "smith", "sword", 2, "buy:1").error == EEconomyError::DuplicateRequest);
	return true;
}

ECONOMY_TEST(MerchantsAreIndependentTest) // T31, T33, T34
bool MerchantsAreIndependentTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Shop(economy);
	economy.CreateAccount("baker", EOwnerKind::Merchant, {{"food", 5}});
	TestTrue(TEXT("Unlisted"),
		economy.Purchase("player", "baker", "food", 1).error == EEconomyError::NotAllowed);
	FPrice bread;
	bread.merchant = "baker";
	bread.item = "food";
	bread.buy = {{"coins", 2}};
	economy.SetPrice(bread);
	economy.Purchase("player", "baker", "food", 1);
	TestTrue(TEXT("Balances apart"), Held(economy, "baker") == 2 && Held(economy, "smith") == 100);
	TestTrue(TEXT("Sells only"), economy.Sell("player", "baker", "food", 1).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Pays expenses"), bool(economy.Transfer("smith", "baker", {{"coins", 30}})));
	TestTrue(TEXT("Paid"), Held(economy, "smith") == 70 && Held(economy, "baker") == 32);
	TestTrue(TEXT("Removed"), economy.RemovePrice("baker", "food") == EEconomyError::None &&
		!economy.Purchase("player", "baker", "food", 1));
	TestTrue(TEXT("A price keeps its resources"), economy.RemoveResource("sword") == EEconomyError::ResourceInUse);
	return true;
}

ECONOMY_TEST(PriceUpdateKeepsOldTransactionsTest) // T35, T36
bool PriceUpdateKeepsOldTransactionsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FPrice price;
	Shop(economy, &price);
	const int64_t id = economy.Purchase("player", "smith", "sword", 1).transactionId;
	price.buy = {{"coins", 50}};
	price.sell = {{"coins", 1}};
	economy.SetPrice(price);
	TestEqual(TEXT("New price"), Cost(economy), int64_t(50));
	TestEqual(TEXT("Buy and sell apart"), economy.QuoteSale("player", "smith", "sword", 1).price[0].amount,
		int64_t(1));
	economy.Refund(id, 1);
	TestEqual(TEXT("Refunded at the old price"), Held(economy, "player"), int64_t(100));
	// Several resources at once.
	price.buy = {{"coins", 5}, {"wood", 2}};
	economy.SetPrice(price);
	TestTrue(TEXT("Wood missing"), !economy.Purchase("player", "smith", "sword", 1));
	TestEqual(TEXT("Coins kept"), Held(economy, "player"), int64_t(100));
	economy.Grant("player", {{"wood", 2}});
	TestTrue(TEXT("Both paid"), bool(economy.Purchase("player", "smith", "sword", 1)));
	TestTrue(TEXT("Taken"), Held(economy, "player") == 95 && Held(economy, "player", "wood") == 0);
	return true;
}

ECONOMY_TEST(SupplyAndDemandPricingTest) // T37
bool SupplyAndDemandPricingTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FPrice price;
	Shop(economy, &price);
	price.stepBp = 1000; // 10% per unit
	price.unlimited = true;
	economy.SetPrice(price);
	economy.Purchase("player", "smith", "sword", 2);
	TestEqual(TEXT("Buying raises"), Cost(economy), int64_t(12));
	TestEqual(TEXT("Stock untouched"), Held(economy, "smith", "sword"), int64_t(20));
	economy.Sell("player", "smith", "sword", 2);
	economy.Grant("player", {{"sword", 1}});
	economy.Sell("player", "smith", "sword", 1);
	TestEqual(TEXT("Selling lowers"), Cost(economy), int64_t(9));
	TestEqual(TEXT("Sum"), Sum(economy, "sword"), int64_t(0));
	return true;
}

ECONOMY_TEST(RoundTripsNeverGainTest) // T37, review
bool RoundTripsNeverGainTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	FPrice price;
	Shop(economy, &price);
	price.buy = {{"coins", 100}};
	price.sell = {{"coins", 100}}; // no spread at all
	price.stepBp = 300;
	price.unlimited = true;
	economy.SetPrice(price);
	economy.Grant("player", {{"coins", 100000}});
	const int64_t before = Held(economy, "player");
	for (int round = 0; round < 5; ++round)
	{
		economy.Purchase("player", "smith", "sword", 10);
		for (int i = 0; i < 10; ++i) // sold back one by one
		{
			economy.Sell("player", "smith", "sword", 1);
		}
	}
	TestEqual(TEXT("Buy in one go, sell in pieces"), Held(economy, "player"), before);
	economy.Grant("player", {{"sword", 10}});
	economy.Grant("smith", {{"coins", 10000}});
	for (int round = 0; round < 5; ++round)
	{
		TestTrue(TEXT("Sold"), bool(economy.Sell("player", "smith", "sword", 10)));
		for (int i = 0; i < 10; ++i)
		{
			economy.Purchase("player", "smith", "sword", 1);
		}
	}
	TestEqual(TEXT("Sell first, buy in pieces"), Held(economy, "player"), before);
	price.sell = {{"coins", 500}};
	economy.SetPrice(price);
	TestTrue(TEXT("Never pays more than it asks"),
		economy.QuoteSale("player", "smith", "sword", 1).price[0].amount <= Cost(economy));
	TestTrue(TEXT("Too many stepped units"),
		economy.QuotePurchase("player", "smith", "sword", 100001).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(MarketFluctuatesTest) // T39, T40
bool MarketFluctuatesTest::RunTest(const FString& Parameters)
{
	FEconomy first;
	FEconomy second;
	FPrice price;
	for (FEconomy* economy : {&first, &second})
	{
		Shop(*economy, &price);
		price.buy = {{"coins", 1000}};
		price.fluctuationBp = 2000;
		price.period = 3;
		economy->SetPrice(price);
		economy->SetMarketSeed(7);
	}
	std::vector<int64_t> seen;
	bool same = true;
	bool bounded = true;
	for (int64_t tick = 0; tick < 60; ++tick)
	{
		first.AdvanceTo(tick);
		second.AdvanceTo(tick);
		const int64_t cost = Cost(first);
		same = same && cost == Cost(second);
		bounded = bounded && cost >= 800 && cost <= 1200;
		if (tick % 3 != 0)
		{
			TestEqual(TEXT("Stable within a period"), cost, seen.back());
		}
		seen.push_back(cost);
	}
	TestTrue(TEXT("Deterministic"), same);
	TestTrue(TEXT("Within range"), bounded);
	TestTrue(TEXT("Changes over time"), std::count(seen.begin(), seen.end(), seen[0]) < 60);
	FEconomy loaded;
	loaded.Import(first.Export());
	TestEqual(TEXT("Same after a load"), Cost(loaded), Cost(first));
	second.SetMarketSeed(8);
	int different = 0;
	for (int64_t tick = 60; tick < 90; tick += 3)
	{
		first.AdvanceTo(tick);
		second.AdvanceTo(tick);
		different += Cost(first) != Cost(second) ? 1 : 0;
	}
	TestTrue(TEXT("The seed matters"), different > 0);
	return true;
}
