#include "MovementTests.h"
#include "Framework/AutomationShim.h"

#include <algorithm>
#include <cstdio>

extern "C" MOVEMENTTESTS_API int MT_RunTests(const char* filter, int quiet)
{
	// Registration order depends on static-init order across translation units; sort for stable output.
	std::vector<FTestRegistry::FEntry> entries = FTestRegistry::Entries();
	std::sort(entries.begin(), entries.end(),
	          [](const FTestRegistry::FEntry& a, const FTestRegistry::FEntry& b) { return a.name < b.name; });

	const std::string needle = filter ? filter : "";
	int matched = 0;
	int failed = 0;
	long checks = 0;
	for (const FTestRegistry::FEntry& entry : entries)
	{
		if (entry.name.find(needle) == std::string::npos)
		{
			continue;
		}
		++matched;
		std::unique_ptr<FAutomationTestBase> test = entry.factory();
		const bool returned = test->RunTest(FString());
		checks += test->GetCheckCount();
		const bool passed = returned && test->GetErrors().empty();
		failed += passed ? 0 : 1;
		if (!passed || !quiet)
		{
			std::printf("[ %s ] %s\n", passed ? "PASS" : "FAIL", entry.name.c_str());
		}
		for (const std::string& error : test->GetErrors())
		{
			std::printf("         %s\n", error.c_str());
		}
	}
	std::printf("\n%d tests, %d passed, %d failed (%ld checks)\n", matched, matched - failed, failed, checks);
	return matched == 0 ? -1 : failed;
}
