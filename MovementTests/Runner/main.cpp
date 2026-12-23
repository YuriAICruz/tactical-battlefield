// MovementTestRunner [--filter <text>] [--quiet]. Exit code = failed tests, 2 = nothing matched the filter.
#include "MovementTests.h"

#include <cstring>

#if defined(_MSC_VER)
#include <crtdbg.h>
#include <cstdlib>
#endif

int main(int argc, char** argv)
{
#if defined(_MSC_VER)
	// A failed assert ends the run with a message, never a dialog that waits for a click.
	_set_error_mode(_OUT_TO_STDERR);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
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
