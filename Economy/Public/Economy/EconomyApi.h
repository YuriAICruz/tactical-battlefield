#pragma once

// Import/export macro of Economy.dll. ECONOMY_STATIC: compile the sources into the client instead.
#if defined(ECONOMY_STATIC)
#define ECONOMY_API
#elif defined(_WIN32)
#if defined(ECONOMY_EXPORTS)
#define ECONOMY_API __declspec(dllexport)
#else
#define ECONOMY_API __declspec(dllimport)
#endif
#else
#define ECONOMY_API __attribute__((visibility("default")))
#endif

#ifdef _MSC_VER
// STL members of exported classes: client and DLL are built with the same compiler and runtime.
#pragma warning(disable : 4251)
#endif
