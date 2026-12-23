#pragma once
#include "Camera/View.hpp"

namespace ge {
// Normalized device coordinates range from -1 to 1. Decorations do not affect selection.
[[nodiscard]] Cell pickSurface(const View& view, float screenX, float screenY);
} // namespace ge
