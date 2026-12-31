#pragma once
#include "Platform/GridTypes.h"
#include <algorithm>
#include <cmath>

// A height in steps, rounded and kept within what a corner can store.
inline int16 SaturateSteps(double steps)
{
	return static_cast<int16>(std::clamp(std::round(steps), -32768.0, 32767.0));
}
