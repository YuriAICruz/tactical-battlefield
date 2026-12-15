#pragma once

// C API exported by GridTests.dll, the automation tests of Grid.dll (no Battlefield.dll involved). Same shape as
// BattlefieldTests.h, so any host (the bundled runner, a CI script via ctypes/P-Invoke...) can drive the suite.

#if defined(_WIN32)
#if defined(GRIDTESTS_EXPORTS)
#define GRIDTESTS_API __declspec(dllexport)
#else
#define GRIDTESTS_API __declspec(dllimport)
#endif
#else
#define GRIDTESTS_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Called once per executed test. `errors` holds one failure per line (empty when the test passed).
typedef void (*GT_ResultCallback)(const char* testName, int passed, int checks, const char* errors, void* userData);

// Number of registered tests.
GRIDTESTS_API int GT_GetTestCount(void);

// Full name of a test ("Hellmarch.Grid.Path.ShortestLengthTest") or NULL if index is out of range.
GRIDTESTS_API const char* GT_GetTestName(int index);

// Runs every test whose name contains `filter` (NULL or "" runs all of them).
// Returns the number of FAILED tests; -1 if the filter matched nothing.
GRIDTESTS_API int GT_RunTests(const char* filter, GT_ResultCallback callback, void* userData);

// Routes Grid.dll's log (FGridLog) to stderr (0 = silent, the default). Tests that install their own sink put the
// previous one back when they finish.
GRIDTESTS_API void GT_SetVerboseLog(int enabled);

#ifdef __cplusplus
}
#endif
