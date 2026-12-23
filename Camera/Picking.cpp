#include "Camera/Picking.hpp"
#include "Graphics/WaveBounds.hpp"
#include "World/HeightField.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace ge {
namespace {
struct ProjectedVertex {
    Point screen;
    float height;
};

[[nodiscard]] std::optional<float>
intersectTriangle(const Point cursor, ProjectedVertex first, ProjectedVertex second, ProjectedVertex third) {
    const auto [a, heightA] = first;
    const auto [b, heightB] = second;
    const auto [c, heightC] = third;
    const float determinant = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::abs(determinant) < 1e-12f) {
        return std::nullopt;
    }
    const float u = ((cursor.x - a.x) * (c.y - a.y) - (cursor.y - a.y) * (c.x - a.x)) / determinant;
    const float v = ((cursor.y - a.y) * (b.x - a.x) - (cursor.x - a.x) * (b.y - a.y)) / determinant;
    if (constexpr float edgeTolerance = 0.00001f;
        u < -edgeTolerance || v < -edgeTolerance || u + v > 1 + edgeTolerance) {
        return std::nullopt;
    }
    return heightA + u * (heightB - heightA) + v * (heightC - heightA);
}

[[nodiscard]] int gridCoordinate(const float coordinate) {
    return std::clamp(static_cast<int>((coordinate + halfSpan) / spacing), 0, resolution - 1);
}

enum class Layer { terrain, water };

class PickingRay {
    const View& view;
    const HeightField& field = heightField();
    Point cursor;
    Point origin;
    float closestHeight = bathymetry::rockBase;
    Cell selected = none;

    [[nodiscard]] Point atHeight(const float height) const {
        return {.x = origin.x + view.sinYaw * height * view.cosPitch / view.sinPitch,
                .y = origin.y + view.cosYaw * height * view.cosPitch / view.sinPitch};
    }

    [[nodiscard]] ProjectedVertex project(const int index, const Layer layer) const {
        Point position = HeightField::xy(index % stride, index / stride);
        float height = field.samples[index];
        if (layer == Layer::water) {
            const auto [waveX, waveY, waveZ] =
                waves::displacement(position.x, position.y, view.seconds, seaZ - height);
            position.x += waveX;
            position.y += waveY;
            height = seaZ + waveZ;
        }
        return {.screen = view.project(position, height), .height = height};
    }

    void consider(const std::optional<float> hit, const float minHeight) {
        if (!hit || *hit <= closestHeight || *hit < minHeight) {
            return;
        }
        if (const Cell candidate = locate(atHeight(*hit)); candidate.valid()) {
            closestHeight = *hit;
            selected = candidate;
        }
    }

    // Only the part of the ray inside this layer can intersect its triangles.
    void trace(const Layer layer) {
        const float lower = view.inspectBed > 0.5f ? bathymetry::low : seaZ - verticalWaveMargin;
        const float upper = layer == Layer::water ? seaZ + verticalWaveMargin : openLand * 0.01f;
        const auto [startX, startY] = atHeight(lower);
        const auto [endX, endY] = atHeight(upper);
        const int left = gridCoordinate(std::min(startX, endX) - horizontalWaveMargin);
        const int right = gridCoordinate(std::max(startX, endX) + horizontalWaveMargin);
        const int top = gridCoordinate(std::min(startY, endY) - horizontalWaveMargin);
        const int bottom = gridCoordinate(std::max(startY, endY) + horizontalWaveMargin);
        const float minHeight = view.inspectBed > 0.5f ? bathymetry::rockBase : lower;
        for (int row = top; row <= bottom; ++row) {
            for (int col = left; col <= right; ++col) {
                const int index = row * stride + col;
                const auto a = project(index, layer);
                const auto c = project(index + stride + 1, layer);
                for (const int offset : {1, stride}) {
                    const auto b = project(index + offset, layer);
                    consider(intersectTriangle(cursor, a, b, c), minHeight);
                }
            }
        }
    }

  public:
    PickingRay(const View& cameraView, const Point screen)
        : view(cameraView), cursor(screen), origin(view.offset(screen.x, screen.y)) {
        origin.x += view.focusX;
        origin.y += view.focusY;
    }

    [[nodiscard]] Cell closestCell() {
        trace(Layer::terrain);
        if (view.inspectBed < 0.5f) {
            trace(Layer::water);
        }
        return selected;
    }
};
} // namespace

Cell pickSurface(const View& view, const float x, const float y) {
    if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1 || std::abs(y) > 1) {
        return none;
    }
    return PickingRay(view, {.x = x, .y = y}).closestCell();
}
} // namespace ge
