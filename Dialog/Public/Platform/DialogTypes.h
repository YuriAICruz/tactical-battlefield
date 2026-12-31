#pragma once

// Platform layer of Dialog.dll: fixed-width aliases, the export macro and the standard headers the public API uses.
// The aliases are the same as Grid's and Battlefield's, so a client may include all three.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#if defined(DIALOG_STATIC)
#define DIALOG_API
#elif defined(_WIN32)
#if defined(DIALOG_EXPORTS)
#define DIALOG_API __declspec(dllexport)
#else
#define DIALOG_API __declspec(dllimport)
#endif
#else
#define DIALOG_API __attribute__((visibility("default")))
#endif

#if defined(_MSC_VER)
// Exported classes expose std:: members. Client and DLL are always built with the same toolchain and runtime.
#pragma warning(disable : 4251)
#endif

using int32 = std::int32_t;
using int64 = std::int64_t;
using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using FName = std::string;
