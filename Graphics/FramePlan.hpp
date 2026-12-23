#pragma once
#include "Camera/View.hpp"
#include <optional>

namespace ge {
// A view change invalidates both caches. The selection and grid are present
// only in the opaque pass. Water time and optics never affect either cache.
struct FramePlan {
    bool reflection;
    bool terrain;
    bool water;
    bool storeDepth;
};

class FrameHistory {
    struct Pose {
        float focusX, focusY, cosYaw, sinYaw, sinPitch, cosPitch, scaleX, scaleY;
        bool operator==(const Pose&) const = default;
    };

    struct SurfaceKey {
        Pose pose;
        float grid, q, r;
        bool operator==(const SurfaceKey&) const = default;
    };

    std::optional<Pose> mirrored;
    std::optional<SurfaceKey> previous;
    bool depthReady = false;

  public:
    void reset() {
        *this = FrameHistory{};
    }

    [[nodiscard]] FramePlan next(const View& v, const bool cacheAvailable = true) {
        // Inspection uses time-dependent underwater illumination every frame.
        // It writes neither cached color nor cached depth.
        if (v.inspectBed > 0.5f) {
            return {.reflection = false, .terrain = true, .water = false, .storeDepth = false};
        }
        Pose pose{.focusX = v.focusX,
                  .focusY = v.focusY,
                  .cosYaw = v.cosYaw,
                  .sinYaw = v.sinYaw,
                  .sinPitch = v.sinPitch,
                  .cosPitch = v.cosPitch,
                  .scaleX = v.scaleX,
                  .scaleY = v.scaleY};
        SurfaceKey key{.pose = pose, .grid = v.grid, .q = v.selectedQ, .r = v.selectedR};
        const bool refresh = mirrored != pose;
        if (!cacheAvailable) {
            mirrored = pose;
            previous.reset();
            depthReady = false;
            return {.reflection = refresh, .terrain = true, .water = true, .storeDepth = false};
        }
        const bool stable = previous == key;
        const bool reuse = stable && depthReady;
        // No extra depth copy during a pan. Arm the cache only when the
        // same camera has been submitted twice in succession.
        mirrored = pose;
        previous = key;
        depthReady = stable;
        return {.reflection = refresh, .terrain = !reuse, .water = true, .storeDepth = stable && !reuse};
    }
};
} // namespace ge
