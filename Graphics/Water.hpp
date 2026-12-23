#pragma once
#include <cmath>
#include <algorithm>

namespace ge::waves {
// These files are shared by the CPU and HLSL. Dependency order is significant.
// clang-format off
using std::clamp;
using std::sin;
using std::exp;
using std::cos;
using std::sqrt;
using std::pow;
using uint=unsigned int;
using std::floor;
using std::abs;
#include "Water/Shaders/Waves.hlsli"
#include "Water/Shaders/Seabed.hlsli"
#include "Water/Shaders/Foam.hlsli"
#include "Water/Shaders/WaterLighting.hlsli"
// clang-format on
} // namespace ge::waves
