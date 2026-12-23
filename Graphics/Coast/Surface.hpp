#pragma once
#include "Graphics/Coast/Colour.hpp"
#include <algorithm>
#include <vector>

namespace ge::coast {
constexpr int size = 3072;
constexpr float texels = size / (2.0f * halfSpan);

struct Atlas {
    std::vector<Tint> pixels;
    std::vector<Tint> lighting;
    explicit Atlas(const Ground& mesh);

    [[nodiscard]] Colour sample(const float x, const float y) const {
        const float u = std::clamp((x + halfSpan) * texels - 0.5f, 0.0f, size - 1.01f);
        const float v = std::clamp((y + halfSpan) * texels - 0.5f, 0.0f, size - 1.01f);
        const int i = static_cast<int>(u);
        const int j = static_cast<int>(v);
        auto read = [&](const int k) {
            const auto t = pixels[k];
            return Colour{.r = static_cast<float>(t.r),
                          .g = static_cast<float>(t.g),
                          .b = static_cast<float>(t.b)};
        };
        const int start = j * size + i;
        return mix(mix(read(start), read(start + 1), u - i),
                   mix(read(start + size), read(start + size + 1), u - i),
                   v - j);
    }
};

[[nodiscard]] const Atlas& atlas();
} // namespace ge::coast
