// MovementTestRunner [--filter <text>] [--quiet]. Exit code = failed tests, 2 = nothing matched the filter.
#include "MovementTests.h"

#include <cstring>

int main(int argc, char** argv)
{
	const char* filter = nullptr;
	bool quiet = false;
	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc)
		{
			filter = argv[++i];
		}
		else if (std::strcmp(argv[i], "--quiet") == 0)
		{
			quiet = true;
		}
	}
	const int result = MT_RunTests(filter, quiet ? 1 : 0);
	return result < 0 ? 2 : result;
}
