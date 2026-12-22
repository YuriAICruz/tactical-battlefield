// Console runner of the Dialog tests.
//   DialogTestRunner [--filter <text>] [--list] [--quiet]
// Exit code = number of failed tests (0 = success), 2 = nothing matched the filter.

#include "Framework/AutomationShim.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>

int main(int argc, char** argv)
{
	const char* filter = "";
	bool list = false;
	bool quiet = false;
	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc)
		{
			filter = argv[++i];
		}
		else if (std::strcmp(argv[i], "--list") == 0)
		{
			list = true;
		}
		else if (std::strcmp(argv[i], "--quiet") == 0)
		{
			quiet = true;
		}
		else
		{
			std::printf("usage: %s [--filter <text>] [--list] [--quiet]\n", argv[0]);
			return 1;
		}
	}

	// Registration order depends on static-init order across translation units; sort for stable output.
	std::vector<FTestRegistry::FEntry> entries = FTestRegistry::Entries();
	std::sort(entries.begin(), entries.end(),
	          [](const FTestRegistry::FEntry& a, const FTestRegistry::FEntry& b) { return a.name < b.name; });

	int run = 0;
	int failed = 0;
	long checks = 0;
	for (const FTestRegistry::FEntry& entry : entries)
	{
		if (entry.name.find(filter) == std::string::npos)
		{
			continue;
		}
		if (list)
		{
			std::printf("%s\n", entry.name.c_str());
			++run;
			continue;
		}

		std::unique_ptr<FAutomationTestBase> test = entry.factory();
		bool passed = false;
		try
		{
			passed = test->RunTest(FString());
		}
		catch (const std::exception& e)
		{
			test->AddError(std::string("unhandled exception: ") + e.what());
		}
		if (test->GetErrors().empty() && !passed)
		{
			test->AddError("RunTest returned false");
		}

		++run;
		checks += test->GetCheckCount();
		if (test->GetErrors().empty())
		{
			if (!quiet)
			{
				std::printf("[ PASS ] %s\n", entry.name.c_str());
			}
			continue;
		}
		++failed;
		std::printf("[ FAIL ] %s\n", entry.name.c_str());
		for (const std::string& error : test->GetErrors())
		{
			std::printf("         %s\n", error.c_str());
		}
	}

	if (run == 0)
	{
		std::printf("No test matches filter '%s'\n", filter);
		return 2;
	}
	if (!list)
	{
		std::printf("\n%d tests, %d passed, %d failed (%ld checks)\n", run, run - failed, failed, checks);
	}
	return failed;
}
