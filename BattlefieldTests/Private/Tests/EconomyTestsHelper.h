#pragma once

#include "Economy/Economy.h"
#include "Framework/AutomationShim.h"

#define ECONOMY_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Economy." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

namespace EconomyTests
{
inline FResourceDef Resource(const std::string& id, EResourceKind kind = EResourceKind::Abstract)
{
	FResourceDef definition;
	definition.id = id;
	definition.kind = kind;
	return definition;
}

/** coins, wood, stone, food and a player holding nothing. */
inline void Setup(FEconomy& economy)
{
	economy.RegisterResource(Resource("coins", EResourceKind::Monetary));
	economy.RegisterResource(Resource("wood", EResourceKind::Physical));
	economy.RegisterResource(Resource("stone", EResourceKind::Physical));
	economy.RegisterResource(Resource("food", EResourceKind::Physical));
	economy.CreateAccount("player", EOwnerKind::Player);
}

/** The sum of every balance of `resource`: 0 in a consistent economy. */
inline int64_t Sum(const FEconomy& economy, const std::string& resource)
{
	int64_t sum = 0;
	for (const auto& [key, amount] : economy.Export().balances)
	{
		if (key.second == resource)
		{
			sum += amount;
		}
	}
	return sum;
}
}

// The test macros compare and print values; errors print as their number.
