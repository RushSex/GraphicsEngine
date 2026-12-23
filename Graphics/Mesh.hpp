#pragma once
#include "Graphics/Geometry.hpp"

namespace ge {
// The live renderer retains only the height field after the upload fence.
[[nodiscard]] Ground buildGround();
// Shared by the CPU reference renderer and the tests.
[[nodiscard]] const Ground& groundMesh();
} // namespace ge
