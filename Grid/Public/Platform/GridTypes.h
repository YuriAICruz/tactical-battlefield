#pragma once

// Platform layer of Grid.dll: fixed-width aliases, the DLL export macro and the standard headers the grid relies on.
// Battlefield's Platform/CoreTypes.h includes this file, so both DLLs share one set of aliases.

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// DLL export / import
//   GRID_EXPORTS : defined while building the Grid DLL itself.
//   GRID_STATIC  : defined when the Grid sources are compiled into a static lib / directly. Independent of
//                  BATTLEFIELD_STATIC: Grid is a SHARED target in CMake, so a client that wants it static must
//                  compile Grid/Private itself and define this too.
// ---------------------------------------------------------------------------
#if defined(GRID_STATIC)
#define GRID_API
#elif defined(_WIN32)
#if defined(GRID_EXPORTS)
#define GRID_API __declspec(dllexport)
#else
#define GRID_API __declspec(dllimport)
#endif
#else
#define GRID_API __attribute__((visibility("default")))
#endif

#if defined(_MSC_VER)
// Exported classes expose std:: members (vectors, maps...). Client and DLLs are always built with the same
// toolchain/runtime, so the C4251 warning is noise here.
#pragma warning(disable : 4251)
#endif

// ---------------------------------------------------------------------------
// Fixed-width aliases (same names Unreal uses, so the transpiled code stays readable)
// ---------------------------------------------------------------------------
using int8 = std::int8_t;
using int16 = std::int16_t;
using int32 = std::int32_t;
using int64 = std::int64_t;
using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
