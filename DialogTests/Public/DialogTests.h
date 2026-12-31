#pragma once

// C API exported by DialogTests.dll, the automation tests of Dialog.dll. Same shape as GridTests.h, so any host (the
// bundled runner, a CI script via ctypes/P-Invoke...) can drive the suite.

#if defined(_WIN32)
#if defined(DIALOGTESTS_EXPORTS)
#define DIALOGTESTS_API __declspec(dllexport)
#else
#define DIALOGTESTS_API __declspec(dllimport)
#endif
#else
#define DIALOGTESTS_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Called once per executed test. `errors` holds one failure per line (empty when the test passed).
typedef void (*DT_ResultCallback)(const char* testName, int passed, int checks, const char* errors, void* userData);

// Number of registered tests.
DIALOGTESTS_API int DT_GetTestCount(void);

// Full name of a test (one of "Hellmarch.Dialog.*") or NULL if index is out of range.
DIALOGTESTS_API const char* DT_GetTestName(int index);

// Runs every test whose name contains `filter` (NULL or "" runs all of them).
// Returns the number of FAILED tests; -1 if the filter matched nothing.
DIALOGTESTS_API int DT_RunTests(const char* filter, DT_ResultCallback callback, void* userData);

#ifdef __cplusplus
}
#endif
