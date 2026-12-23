#include "Graphics/Coast/Surface.hpp"
#include "Graphics/Mesh.hpp"
#include <cstddef>
#include <atomic>
#include <cmath>
#include <span>
#include <thread>

namespace ge::coast {
namespace {
struct SunDepth {
    std::vector<float> z;

    static Point project(const Vertex v) {
        return {.x = (v.x + halfSpan - v.z * sunX) * texels - 0.5f,
                .y = (v.y + halfSpan - v.z * sunY) * texels - 0.5f};
    }

    explicit SunDepth(const Ground& mesh) : z(size * size, bathymetry::rockBase) {
        for (std::size_t k = 0; k < mesh.indices.size(); k += 3) {
            const Vertex a = mesh.vertices[mesh.indices[k]];
            const Vertex b = mesh.vertices[mesh.indices[k + 1]];
            const Vertex c = mesh.vertices[mesh.indices[k + 2]];

            const auto [aX, aY] = project(a);
            const auto [bX, bY] = project(b);
            const auto [cX, cY] = project(c);
            const float det = (bX - aX) * (cY - aY) - (bY - aY) * (cX - aX);
            if (std::abs(det) < 0.00001f) {
                continue;
            }
            const int x0 = std::max(0, static_cast<int>(std::min({aX, bX, cX})));
            const int x1 = std::min(size - 1, static_cast<int>(std::max({aX, bX, cX})));
            const int y0 = std::max(0, static_cast<int>(std::min({aY, bY, cY})));
            const int y1 = std::min(size - 1, static_cast<int>(std::max({aY, bY, cY})));
            for (int y = y0; y <= y1; y++) {
                for (int x = x0; x <= x1; x++) {
                    const float u = ((x - aX) * (cY - aY) - (y - aY) * (cX - aX)) / det;
                    const float v = ((y - aY) * (bX - aX) - (x - aX) * (bY - aY)) / det;
                    if (u < 0 || v < 0 || u + v > 1) {
                        continue;
                    }
                    auto& depth = z[y * size + x];
                    depth = std::max(depth, a.z + u * (b.z - a.z) + v * (c.z - a.z));
                }
            }
        }
    }

    [[nodiscard]] float occlusion(const float x, const float y, const float height) const {
        // Very short contact shadow around roots and stone bases.
        const auto [projectedX, projectedY] = project({.x = x, .y = y, .z = height, .tint = {}});
        const int i = static_cast<int>(projectedX);
        const int j = static_cast<int>(projectedY);
        if (i < 5 || j < 5 || i >= size - 5 || j >= size - 5) {
            return 0;
        }
        float sum = 0;
        for (int dy = -4; dy <= 4; dy += 4) {
            for (int dx = -4; dx <= 4; dx += 4) {
                sum += waves::rampWater(0.018f, 0.14f, z[(j + dy) * size + i + dx] - height);
            }
        }
        return sum / 9.0f;
    }

    [[nodiscard]] float shade(const float x, const float y, const float height, const float bias = 0) const {
        const auto [projectedX, projectedY] = project({.x = x, .y = y, .z = height, .tint = {}});
        const int i = static_cast<int>(projectedX + 0.5f);
        const int j = static_cast<int>(projectedY + 0.5f);
        if (i < 2 || j < 2 || i >= size - 2 || j >= size - 2) {
            return 0;
        }
        float sum = 0;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                sum += waves::rampWater(0.018f + bias, 0.068f + bias, z[(j + dy) * size + i + dx] - height);
            }
        }
        return sum / 9.0f;
    }
};

struct MaterialSample {
    float x, y, z;
    float dx, dy;
    float broad, field, clump, grit, fleck;
    float mottling;
};

using waves::rampWater;
using waves::seaNoise;

[[nodiscard]] Colour seagrassSurface(const MaterialSample& sample, Colour result) {
    const auto& [x, y, z, dx, dy, broad, field, clump, grit, fleck, mottling] = sample;
    const float beds = seaNoise(1.13f * x + 32 + 0.6f * field, 0.93f * y + 0.52f * clump);
    const float kelp = rampWater(0.53f, 0.759f, beds * 0.63f + clump * 0.21f + grit * 0.16f);
    const float tuft = rampWater(0.48f, 0.71f, 0.55f * grit + 0.29f * clump + 0.16f * fleck);
    Colour bottom =
        mix({.r = 156, .g = 164, .b = 141}, {.r = 230, .g = 215, .b = 173}, 0.46f * broad + 0.54f * field);
    const Colour eelgrass = mix({.r = 21, .g = 46, .b = 48}, {.r = 85, .g = 119, .b = 76}, tuft);
    const float streak = std::sin(34.0f * y + 8.0f * x + 5 * field + 2 * clump);
    bottom = bottom * (1 + mottling + 0.029f * streak);
    result = mix(result, mix(bottom, eelgrass, kelp * (0.84f + 0.16f * tuft)), rampWater(0, 0.14f, seaZ - z));

    return result;
}

struct RockLayer {
    Colour colour;
    float brightness;
};

[[nodiscard]] RockLayer deepRock(const MaterialSample& sample, Colour result, float brightness) {
    const auto& [x, y, z, dx, dy, broad, field, clump, grit, fleck, mottling] = sample;
    // Rough slopes expose stratified rock. Fine sediment collects on
    // flat terraces, where two wavelengths of ripples cross.
    const float grade = std::sqrt(dx * dx + dy * dy);
    const float basalt = rampWater(0.13f, 0.64f, grade + 0.63f * (field - 0.5f) + 0.35f * (clump - 0.5f));
    const float phase = x * 13.0f + y * 47.0f + field * 5.2f + broad * 25.0f + z * 6.0f;
    const float ripples = std::sin(phase) + 0.35f * std::sin(1.83f * phase + clump);
    const float shelf = rampWater(-0.68f, 0.19f, z);
    const float shear = seaNoise(3.2f * x + 6 * z - 1.6f * y, 2.4f * y - 2.8f * z);
    const float seams =
        std::abs(std::sin(z * 13.0f + x * 2.0f + y * 2.7f + field * 3 + clump + 2.2f * shear));
    Colour sediment =
        mix({.r = 96, .g = 119, .b = 135}, {.r = 224, .g = 211, .b = 167}, 0.72f * shelf + 0.28f * broad);
    sediment = sediment * (1 + 0.69f * mottling + 0.07f * ripples);
    Colour rock =
        mix({.r = 58, .g = 66, .b = 79}, {.r = 156, .g = 157, .b = 144}, 0.63f * field + 0.37f * grit);
    rock = rock * (0.82f + 0.18f * rampWater(0.08f, 0.73f, seams) + 0.47f * (shear - 0.5f) +
                   0.23f * (clump - 0.5f) + mottling);
    const float light =
        std::clamp(0.94f + (0.58f * dx + 0.34f * dy) / std::sqrt(1 + grade * grade), 0.36f, 1.29f);
    const float w = 1 - rampWater(0.08f, 0.275f, z);
    brightness = brightness * (1 - w) + light * w;
    result = mix(result, mix(sediment, rock, basalt), w);

    return {.colour = result, .brightness = brightness};
}

[[nodiscard]] Colour meadowSurface(const MaterialSample& sample, const float shore, Colour result) {
    const auto& [x, y, z, dx, dy, broad, field, clump, grit, fleck, mottling] = sample;
    const float meadow = seaNoise(0.49f * x + 4, 0.56f * y + 6);
    const float grassline = shore + 0.135f * (broad - 0.5f) + 0.09f * (field - 0.5f) + mottling * 0.37f;
    Colour grass = mix({.r = 91, .g = 114, .b = 80},
                       {.r = 184, .g = 171, .b = 104},
                       rampWater(0.18f, 0.89f, meadow * 0.66f + 0.34f * broad));
    const float dry = rampWater(0.59f, 0.83f, 0.34f * broad + 0.44f * field + 0.22f * clump);
    grass = mix(grass, {.r = 195, .g = 168, .b = 104}, 0.67f * dry);
    grass = grass * (1.0f + mottling * 1.35f + 0.035f * std::sin(y * 120 + x * 17 + clump * 24));
    result = mix(result, grass, rampWater(0.788f, 0.945f, grassline));

    return result;
}

[[nodiscard]] Colour
material(const float x, const float y, const float z, const float dx, const float dy, const float shadow) {
    // Rotate successive octaves to break up the square noise lattice.
    const float broad = seaNoise(0.77f * x, 0.77f * y + 12);
    const float field = seaNoise(2.4f * x + 1.6f * y, 2.4f * y - 1.6f * x);
    const float clump = seaNoise(6.7f * x - 2 * y, 6.7f * y + 2 * x);
    const float grit = seaNoise(24 * x, 24 * y);
    const float fleck = seaNoise(69 * x + 31 * y, 69 * y - 31 * x);
    const float mottling =
        (field - 0.5f) * 0.16f + (clump - 0.5f) * 0.15f + (grit - 0.5f) * 0.1f + (fleck - 0.5f) * 0.13f;
    float brightness =
        std::clamp(0.97f + (0.33f * dx + 0.19f * dy) / std::sqrt(1 + dx * dx + dy * dy), 0.65f, 1.14f);
    const Colour sand =
        mix({.r = 196, .g = 171, .b = 139}, {.r = 249, .g = 228, .b = 186}, 0.45f * field + 0.55f * broad);
    const float shore = z + 0.026f * (clump - 0.5f) + 0.014f * (grit - 0.5f);
    const Colour wet = mix({.r = 188, .g = 164, .b = 133}, sand, rampWater(0.72f, 0.794f, shore));
    Colour result = wet * (1 + 0.54f * mottling);

    const MaterialSample sample{.x = x,
                                .y = y,
                                .z = z,
                                .dx = dx,
                                .dy = dy,
                                .broad = broad,
                                .field = field,
                                .clump = clump,
                                .grit = grit,
                                .fleck = fleck,
                                .mottling = mottling};
    if (z < seaZ) {
        result = seagrassSurface(sample, result);
        if (z < 0.275f) {
            const auto [rockColour, rockBrightness] = deepRock(sample, result, brightness);
            brightness = rockBrightness;
            result = rockColour;
        }
    } else {
        result = meadowSurface(sample, shore, result);
    }
    result = result * brightness;
    return mix(result,
               {.r = result.r * 0.46f + 4, .g = result.g * 0.51f + 5, .b = result.b * 0.62f + 11},
               shadow);
}

void bakeLighting(const Ground& mesh, const SunDepth& sun, std::span<Tint> lighting) {
    for (std::size_t i = groundCount; i < mesh.vertices.size(); i++) {
        const auto [vertexX, vertexY, vertexZ, vertexTint] = mesh.vertices[i];
        const float shadow = sun.shade(vertexX, vertexY, vertexZ);
        const float contact = 1.0f - rampWater(0, 0.14f, vertexZ - Ground::bedAt(vertexX, vertexY));
        const float damp = vertexTint.material == std::to_underlying(Material::stone)
                               ? 1.0f - rampWater(0.7f, 0.79f, vertexZ)
                               : 0.0f;
        const float light = 1.0f - 0.32f * shadow - 0.22f * contact - 0.13f * damp;
        lighting[i - groundCount] = pack({.r = vertexTint.r * light + 3 * shadow,
                                          .g = vertexTint.g * light + 6 * shadow,
                                          .b = vertexTint.b * light + 11 * shadow},
                                         vertexTint.material);
    }
}

[[nodiscard]] std::vector<unsigned char> contactShadows(const Ground& mesh) {
    // Ground contact softens the transition below the reefs. Only the
    // small footprint of each stone or polyp is touched during the bake.
    std::vector<unsigned char> contact(size * size);
    for (const auto [anchorX, anchorY, anchorRadius] : mesh.contacts) {
        const float x = (anchorX + halfSpan) * texels - 0.5f;
        const float y = (anchorY + halfSpan) * texels - 0.5f;
        const float radius = anchorRadius * texels;
        for (int j = std::max(0, static_cast<int>(y - radius));
             j <= std::min(size - 1, static_cast<int>(y + radius));
             j++) {
            for (int i = std::max(0, static_cast<int>(x - radius));
                 i <= std::min(size - 1, static_cast<int>(x + radius));
                 i++) {
                const float d2 = ((i - x) * (i - x) + (j - y) * (j - y)) / (radius * radius);
                const float dark = 1.0f - rampWater(0.07f, 1.0f, d2);
                contact[j * size + i] = std::max(contact[j * size + i], channel(255.0f * dark));
            }
        }
    }

    return contact;
}

void bakeSurface(const SunDepth& sun, const std::span<const unsigned char> contact, std::span<Tint> pixels) {
    // The axial coordinates of any visible point deviate from the cell
    // centre by at most 2/3. Keep a two-texel guard for bilinear filtering.
    constexpr float limit = mapRadius + 2.0f / 3.0f;
    constexpr int strip = 16;
    std::atomic next{0};
    auto bakeRow = [&](const int j) {
        const float y = (j + 0.5f) / texels - halfSpan;
        if (std::abs(y) > limit * 1.5f + 2.0f / texels) {
            return;
        }
        const float halfWidth = root3 * (limit - std::abs(y) / 3.0f);
        const int start = std::max(0, static_cast<int>((halfSpan - halfWidth) * texels) - 2);
        for (int i = start; i < size - start; i++) {
            const float x = (i + 0.5f) / texels - halfSpan;
            const float z = Ground::bedAt(x, y);

            const float dx = (Ground::bedAt(x + spacing, y) - Ground::bedAt(x - spacing, y)) / (2 * spacing);
            const float dy = (Ground::bedAt(x, y + spacing) - Ground::bedAt(x, y - spacing)) / (2 * spacing);
            const float bias = z < 0.28f ? 0.023f * std::min(3.0f, std::abs(dx) + std::abs(dy)) : 0.0f;
            const float shade = 0.78f * sun.shade(x, y, z, bias) + 0.22f * sun.occlusion(x, y, z);
            auto color = material(x, y, z, dx, dy, shade);
            const float ao = contact[j * size + i] / 255.0f;
            color = color * (1.0f - 0.52f * ao);
            pixels[j * size + i] = pack(color, channel(255 * shade));
        }
    };
    auto bake = [&] {
        for (;;) {
            const int first = next.fetch_add(strip, std::memory_order_relaxed);
            if (first >= size) {
                break;
            }
            for (int j = first; j < std::min(first + strip, size); j++) {
                bakeRow(j);
            }
        }
    };
    std::vector<std::jthread> workers;
    const unsigned threads = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    for (unsigned n = 1; n < threads; n++) {
        workers.emplace_back(bake);
    }
    bake();
}

} // namespace

Atlas::Atlas(const Ground& mesh) : pixels(size * size), lighting(mesh.vertices.size() - groundCount) {
    const SunDepth sun(mesh);
    bakeLighting(mesh, sun, lighting);
    const auto contact = contactShadows(mesh);
    bakeSurface(sun, contact, pixels);
}

const Atlas& atlas() {
    static const Atlas surface(groundMesh());
    return surface;
}
} // namespace ge::coast
