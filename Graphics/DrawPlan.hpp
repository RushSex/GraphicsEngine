#pragma once
#include "Camera/View.hpp"
#include "Graphics/Geometry.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge {
// Order is significant at coincident triangles. Ranges only split the original
// index stream, so both rasterizers see the same primitive ordering.
enum class Pass : int { Reflection = -1, Terrain = 0, Water = 1 };

struct Bounds {
    float x0 = 1e9f, y0 = 1e9f, z0 = 1e9f, x1 = -1e9f, y1 = -1e9f, z1 = -1e9f;
    void extend(const Vertex& vertex);
    [[nodiscard]] bool visible(const View& view, Pass pass) const;
};

struct DrawRange {
    Index first, count, base;
};

struct Batch {
    DrawRange range;
    Bounds bounds;
    bool grid;
};

class DrawPlan {
    std::vector<Batch> batches;

    std::size_t indexCount;
    std::size_t vertexCount;
    void split(const Ground& mesh, Index start, Index stop, bool grid);

  public:
    explicit DrawPlan(const Ground& mesh);
    void pack(std::span<const Index> source, std::span<std::uint16_t> destination) const;

    [[nodiscard]] std::span<const Batch> units() const {
        return batches;
    }

    template <class Emit> void visit(const View& view, const Pass pass, Emit&& emit) const {
        DrawRange run{};
        for (const auto& [next, batchBounds, batchGrid] : batches) {
            if (pass == Pass::Water && !batchGrid) {
                continue;
            }
            if (!batchBounds.visible(view, pass)) {
                continue;
            }
            if (run.count && run.first + run.count == next.first && run.base == next.base) {
                run.count += next.count;
            } else {
                if (run.count) {
                    emit(run);
                }
                run = next;
            }
        }
        if (run.count) {
            emit(run);
        }
    }
};
} // namespace ge
