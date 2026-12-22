#pragma once

// Import/export macro of Economy.dll.
#if defined(_WIN32)
#if defined(ECONOMY_EXPORTS)
#define ECONOMY_API __declspec(dllexport)
#else
#define ECONOMY_API __declspec(dllimport)
#endif
#else
#define ECONOMY_API __attribute__((visibility("default")))
#endif
