#pragma once

// Platform layer: replaces the Unreal "CoreMinimal.h" dependencies of the original module
// (DLL export macro and the standard headers the module relies on).
// The fixed-width aliases (int32, uint8...), the standard headers the grid needs and the C4251 pragma live in
// Grid.dll's Platform/GridTypes.h, which this file includes.

#include "Platform/GridTypes.h"

#include <map>
#include <string>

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

// Name of the unit in FBattleController::FUnitData (FName in Unreal).
using FName = std::string;
