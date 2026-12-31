#pragma once

// C API of MovementTests.dll.
#if defined(_WIN32)
#if defined(MOVEMENTTESTS_EXPORTS)
#define MOVEMENTTESTS_API __declspec(dllexport)
#else
#define MOVEMENTTESTS_API __declspec(dllimport)
#endif
#else
#define MOVEMENTTESTS_API __attribute__((visibility("default")))
#endif

// Runs every test whose name contains `filter` (NULL or "" = all) and prints failures (and passes unless `quiet`).
// Returns the number of failed tests, or -1 if nothing matched.
extern "C" MOVEMENTTESTS_API int MT_RunTests(const char* filter, int quiet);
