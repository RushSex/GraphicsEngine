#include "Graphics/DrawPlan.hpp"
#include "Graphics/WaveBounds.hpp"
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace ge {
constexpr Index maxIndex = std::numeric_limits<std::uint16_t>::max();

void Bounds::extend(const Vertex& vertex) {
    x0 = std::min(x0, vertex.x);
    x1 = std::max(x1, vertex.x);
    y0 = std::min(y0, vertex.y);
    y1 = std::max(y1, vertex.y);
    z0 = std::min(z0, vertex.z);
    z1 = std::max(z1, vertex.z);
}

bool Bounds::visible(const View& view, const Pass pass) const {
    const bool sea = pass == Pass::Water;
    const bool mirror = pass == Pass::Reflection;
    if (mirror && z1 < seaZ - 0.00001f) {
        return false;
    }
    // Wave offsets are bounded in both horizontal directions and height.
    const float pad = sea ? horizontalWaveMargin : 0.0f;
    const float dx = 0.5f * (x1 - x0) + pad;
    const float dy = 0.5f * (y1 - y0) + pad;
    const float x = 0.5f * (x1 + x0);
    const float y = 0.5f * (y1 + y0);
    const float u = std::max(0.0f, std::abs(x) - dx);
    const float w = std::max(0.0f, std::abs(y) - dy);
    if (constexpr float edge = mapRadius + 2.0f / 3.0f + 0.001f;
        w > 1.5f * edge || u / root3 + w / 3.0f > edge) {
        return false;
    }
    float z = sea ? seaZ : 0.5f * (z0 + z1);
    const float dz = sea ? verticalWaveMargin : 0.5f * (z1 - z0);
    if (mirror) {
        z = 2 * seaZ - z;
    }
    const auto [centerX, centerY] = view.project({.x = x, .y = y}, z);
    const float sx = std::abs(view.cosYaw) * dx + std::abs(view.sinYaw) * dy;
    const float sy =
        view.sinPitch * (std::abs(view.sinYaw) * dx + std::abs(view.cosYaw) * dy) + view.cosPitch * dz;
    return std::abs(centerX) <= 1.0001f + view.scaleX * sx && std::abs(centerY) <= 1.0001f + view.scaleY * sy;
}

void DrawPlan::split(const Ground& mesh, Index start, const Index stop, const bool grid) {
    // Smaller culling units share a base vertex whenever possible.
    // Contiguous surviving units can be submitted in a single draw.
    Index base = mesh.indices[start];
    const Index budget = grid ? steps * 6 * 12 : 3 * 2048;
    while (start < stop) {
        const Index end = start + std::min(budget, stop - start);
        Index low = mesh.indices[start];
        Index high = low;
        Bounds bounds;
        for (Index k = start; k < end; k++) {
            Index id = mesh.indices[k];
            if (id >= vertexCount) {
                throw std::out_of_range("Vertex index outside mesh");
            }
            low = std::min(low, id);
            high = std::max(high, id);
            bounds.extend(mesh.vertices[id]);
        }
        if (high - low > maxIndex) {
            throw std::runtime_error("Draw batch exceeds 16-bit vertex span");
        }
        if (low < base || high - base > maxIndex) {
            base = low;
        }
        batches.push_back(
            {.range = {.first = start, .count = end - start, .base = base}, .bounds = bounds, .grid = grid});
        start = end;
    }
}

DrawPlan::DrawPlan(const Ground& mesh) : indexCount(mesh.indices.size()), vertexCount(mesh.vertices.size()) {
    if (indexCount > std::numeric_limits<Index>::max()) {
        throw std::length_error("Too many indices");
    }
    std::size_t next = 0;
    for (const auto& block : mesh.chunks) {
        if (block.first != next || block.count < gridSize || block.count % 3 != 0 ||
            block.count > indexCount - next) {
            throw std::invalid_argument("Invalid terrain chunk range");
        }
        next += block.count;
        const Index middle = block.first + gridSize;
        const Index end = block.first + block.count;
        split(mesh, block.first, middle, true);
        if (middle < end) {
            split(mesh, middle, end, false);
        }
    }
    if (next != indexCount) {
        throw std::invalid_argument("Incomplete index coverage");
    }
}

void DrawPlan::pack(const std::span<const Index> source, std::span<std::uint16_t> destination) const {
    if (source.size() != indexCount || destination.size() != indexCount) {
        throw std::invalid_argument("Index count mismatch");
    }
    for (const auto& batch : batches) {
        auto [first, count, base] = batch.range;
        for (Index i = first; i < first + count; i++) {
            const auto id = source[i];
            if (id >= vertexCount || id < base || id - base > maxIndex) {
                throw std::out_of_range("Index outside packed range");
            }
            destination[i] = static_cast<std::uint16_t>(id - base);
        }
    }
}
} // namespace ge
