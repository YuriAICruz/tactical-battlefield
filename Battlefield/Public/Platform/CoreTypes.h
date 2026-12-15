#pragma once

// Platform layer: replaces the Unreal "CoreMinimal.h" dependencies of the original module
// (fixed-width aliases, DLL export macro and the standard headers the module relies on).
// The fixed-width aliases (int32, uint8...) now live in Grid.dll's Platform/GridTypes.h, which this file includes.

#include "Platform/GridTypes.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// DLL export / import
//   BATTLEFIELD_EXPORTS : defined while building the Battlefield DLL itself.
//   BATTLEFIELD_STATIC  : defined when the sources are compiled into a static lib / directly.
// ---------------------------------------------------------------------------
#if defined(BATTLEFIELD_STATIC)
#define BATTLEFIELD_API
#elif defined(_WIN32)
#if defined(BATTLEFIELD_EXPORTS)
#define BATTLEFIELD_API __declspec(dllexport)
#else
#define BATTLEFIELD_API __declspec(dllimport)
#endif
#else
#define BATTLEFIELD_API __attribute__((visibility("default")))
#endif

#if defined(_MSC_VER)
// Exported classes expose std:: members (vectors, std::function...). Client and DLL are always built
// with the same toolchain/runtime, so the C4251 warning is noise here.
#pragma warning(disable : 4251)
#endif

// Name of the unit in FBattleController::FUnitData (FName in Unreal).
using FName = std::string;
