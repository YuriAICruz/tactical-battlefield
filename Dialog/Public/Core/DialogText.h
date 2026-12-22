#pragma once
#include "Platform/DialogTypes.h"

// UTF-8 helpers. A "character" is one code point.

DIALOG_API int32 DialogTextLength(const std::string& text);
DIALOG_API std::string DialogTextPrefix(const std::string& text, int32 characters);
// Splits at '\n', then wraps at spaces to `columns` characters (0 = no wrapping). Longer words are cut.
DIALOG_API std::vector<std::string> WrapDialogText(const std::string& text, int32 columns);
