#include "Graphics/Coast/Dressing.hpp"
#include "Graphics/Coast/Colour.hpp"
#include <array>
#include <cmath>
#include <numbers>

namespace ge::coast {
namespace {
struct Random {
    unsigned state;

    float operator()() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>(state >> 8) * (1.0f / 16777216.0f);
    }
};

constexpr float tau = 2 * std::numbers::pi_v<float>;

struct Scatter {
    Ground& mesh;
    Random rng;

    // Slanted, irregular rings around the long axis. Lower rings receive
    // less sky illumination. Each crown consists of several overlapping lobes.
    struct Shape {
        struct Vector3 {
            float x, y, z;
        };

        Vector3 center;
        Vector3 radii;
        Colour color;
        Material material;
        int sides;
    };

    void addShape(const Shape& shape) {
        const auto [x, y, z] = shape.center;
        const auto [rx, ry, rz] = shape.radii;
        const auto base = shape.color;
        const auto material = shape.material;
        const int sides = shape.sides;
        const bool rock = material == Material::stone;
        const bool wood = material == Material::bark;
        if (z < seaZ && (rock || material == Material::coral)) {
            mesh.contacts.push_back({.x = x, .y = y, .radius = 1.58f * std::max(rx, ry)});
        }
        const float offset = tau * rng();
        const float lean = (rng() - 0.5f) * 0.38f;
        const Index start = static_cast<Index>(mesh.vertices.size());
        for (int layer = 0; layer < 3; layer++) {
            const std::array radii{0.64f, 1.0f, rock ? 0.76f : 0.58f};
            const float r = wood ? 1.0f - 0.32f * layer : radii[layer];
            const std::array elevations{-1.0f, -0.06f, rock ? 0.78f : 0.69f};
            const float elev = elevations[layer];
            for (int j = 0; j < sides; j++) {
                const float az = offset + tau * (j + (rng() - 0.5f) * 0.28f) / sides;
                const float u = std::cos(az);
                const float v = std::sin(az);
                const float size = r * (rock ? 0.85f + rng() * 0.28f : 0.69f + rng() * 0.57f);
                constexpr std::array layerLight{0.39f, 0.75f, 1.08f};
                const float sunlight = (u * sunX + v * sunY) * 0.43f;
                float value = layerLight[layer] + sunlight * (layer == 2 ? 0.59f : 1.0f);
                value *= 0.87f + 0.25f * rng();
                mesh.vertices.push_back(
                    {.x = x + rx * (size * u + lean * elev),
                     .y = y + ry * size * v,
                     .z = std::max(bathymetry::rockBase, z + rz * (elev + (rng() - 0.5f) * 0.34f)),
                     .tint = pack(base * value, material)});
                if (layer) {
                    Index a = start + (layer - 1) * sides + j;
                    Index b = start + (layer - 1) * sides + (j + 1) % sides;
                    Index c = b + sides;
                    Index d = a + sides;
                    mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
                }
            }
        }
        Index top = static_cast<Index>(mesh.vertices.size());
        mesh.vertices.push_back(
            {.x = x + lean * rx, .y = y, .z = z + rz, .tint = pack(base * 1.14f, material)});
        mesh.vertices.push_back({.x = x,
                                 .y = y,
                                 .z = std::max(bathymetry::rockBase, z - rz * 1.04f),
                                 .tint = pack(base * 0.46f, material)});
        for (int j = 0; j < sides; j++) {
            Index a = start + j;
            Index b = start + (j + 1) % sides;
            mesh.indices.insert(mesh.indices.end(), {a + 2 * sides, b + 2 * sides, top, b, a, top + 1});
        }
    }

    void tree(const float x, const float y, const float z, const float height) {
        const float width = height * (0.26f + rng() * 0.17f);
        const Colour green = mix({.r = 56, .g = 87, .b = 68}, {.r = 146, .g = 164, .b = 92}, rng() * 0.92f);
        const float centre = z + 0.68f * height;
        addShape({.center = {.x = x, .y = y, .z = z + 0.21f * height},
                  .radii = {.x = 0.044f * height, .y = 0.044f * height, .z = 0.4f * height},
                  .color = {.r = 85, .g = 63, .b = 40},
                  .material = Material::bark,
                  .sides = 5});
        addShape({.center = {.x = x, .y = y, .z = centre},
                  .radii = {.x = width * 0.79f, .y = width * 0.8f, .z = height * 0.34f},
                  .color = green,
                  .material = Material::leaf,
                  .sides = 8});
        for (int k = 0; k < 8; k++) {
            const float angle = k * 2.4f + rng() * 0.51f;
            const float rad = width * (0.43f + 0.41f * rng());
            const float r = width * (0.36f + rng() * 0.26f);
            const float h = height * (rng() * 0.32f - 0.17f);
            addShape(
                {.center = {.x = x + rad * std::cos(angle), .y = y + rad * std::sin(angle), .z = centre + h},
                 .radii = {.x = r, .y = r * 0.94f, .z = r * 1.07f},
                 .color = green * (0.77f + 1.21f * h / height + 0.32f * rng()),
                 .material = Material::leaf,
                 .sides = 6});
        }
    }

    // Angular basalt plates, scree and small colonies. Roots always use the
    // same triangle interpolant as the rendered terrain, even on steep slopes.
    void reef(const float x, const float y, const float size, const float vitality) {
        const float direction = rng() * tau;
        const Colour rock = mix({.r = 59, .g = 75, .b = 91}, {.r = 144, .g = 141, .b = 121}, rng());
        for (int k = 0; k < 12; k++) {
            const float r = k == 0 ? size : size * (0.09f + 0.73f * rng() * rng());
            const float along = k == 0 ? 0.0f : (rng() - 0.5f) * size * 3.1f;
            const float across = k == 0 ? 0.0f : (rng() - 0.5f) * size * 1.6f;
            const float a = x + along * std::cos(direction) - across * std::sin(direction);
            const float b = y + along * std::sin(direction) + across * std::cos(direction);
            const float z = Ground::bedAt(a, b);
            if (z > 0.19f) {
                continue;
            }
            const float height = r * (0.44f + 0.65f * rng());
            const float width = r * (0.56f + 0.44f * rng());
            const auto shade = rock * (0.75f + 0.4f * rng());
            addShape({.center = {.x = a, .y = b, .z = z},
                      .radii = {.x = r, .y = width, .z = height},
                      .color = shade,
                      .material = Material::stone,
                      .sides = 6});
        }
        if (vitality < 0.56f) {
            return;
        }
        const Colour polyp = mix({.r = 204, .g = 64, .b = 52}, {.r = 244, .g = 154, .b = 66}, rng());
        const float shape = rng();
        for (int k = 0; k < 5; k++) {
            const float a = x + (rng() - 0.5f) * size * 3.2f;
            const float b = y + (rng() - 0.5f) * size * 2.7f;
            const float z = Ground::bedAt(a, b);
            if (z < -0.34f || z > 0.21f) {
                continue;
            }
            const float r = (0.025f + 0.044f * rng()) * vitality;
            if (shape < 0.55f) {
                // Tapered, radiating colonies are rooted below the sediment.
                const float rotation = tau * rng();
                for (int n = 0; n < 9; n++) {
                    const float dir = rotation + 2.4f * n;
                    const float h = r * (0.37f + 1.6f * rng());
                    const float rad = n ? r * rng() * 0.92f : 0.0f;
                    const float px = a + rad * std::cos(dir);
                    const float py = b + rad * std::sin(dir);
                    const float base = Ground::bedAt(px, py);
                    const float width = r * (0.12f + 0.21f * rng());
                    addShape({.center = {.x = px, .y = py, .z = base + 0.36f * h},
                              .radii = {.x = width, .y = width, .z = 0.64f * h},
                              .color = polyp * (0.72f + rng() * 0.41f),
                              .material = Material::coral,
                              .sides = 5});
                    const float lean = width * 1.25f;
                    addShape({.center = {.x = px + lean * std::cos(dir),
                                         .y = py + lean * std::sin(dir),
                                         .z = base + 0.78f * h},
                              .radii = {.x = width * 0.77f, .y = width * 0.77f, .z = h * 0.39f},
                              .color = polyp * 1.09f,
                              .material = Material::coral,
                              .sides = 5});
                }
                continue;
            }
            for (int j = 0; j < 4; j++) {
                const float h = 0.017f + 0.023f * j;
                const float px = a + r * std::cos(j * 2.4f) * 0.52f;
                const float py = b + r * std::sin(j * 2.4f) * 0.52f;
                addShape({.center = {.x = px, .y = py, .z = z + h},
                          .radii = {.x = r, .y = 0.84f * r, .z = 0.018f},
                          .color = polyp * (0.72f + j * 0.14f),
                          .material = Material::coral,
                          .sides = 7});
            }
            addShape({.center = {.x = a, .y = b, .z = z + 0.029f},
                      .radii = {.x = r * 0.42f, .y = r * 0.42f, .z = 0.076f},
                      .color = polyp * 0.61f,
                      .material = Material::coral,
                      .sides = 5});
        }
    }

    void rocks(const float x, const float y, const float size) {
        const Colour tint = mix({.r = 95, .g = 99, .b = 107}, {.r = 161, .g = 145, .b = 129}, rng());
        for (int k = 0; k < 11; k++) {
            const float radius = size * (k == 0 ? 1.0f : 0.11f + std::pow(rng(), 2.0f) * 0.72f);
            const float a = k == 0 ? x : x + (rng() - 0.5f) * size * 3.4f;
            const float b = k == 0 ? y : y + (rng() - 0.5f) * size * 2.4f;
            const float z = Ground::bedAt(a, b);
            const float value = 0.78f + 0.36f * rng();
            const float height = 0.74f + 0.74f * rng();
            const float breadth = 0.52f + 0.44f * rng();
            addShape({.center = {.x = a, .y = b, .z = z},
                      .radii = {.x = radius, .y = radius * breadth, .z = radius * height},
                      .color = tint * value,
                      .material = Material::stone,
                      .sides = 7});
        }
    }
};
} // namespace

void populate(Ground& mesh, const Point corner) {
    constexpr int samplesPerSide = 17;
    Scatter scatter{.mesh = mesh,
                    .rng = {(static_cast<unsigned>((corner.x + halfSpan) / spacing) + 1u) * 987793u +
                            (static_cast<unsigned>((corner.y + halfSpan) / spacing) + 2u) * 24151u}};
    auto& random = scatter.rng;
    Random detail{random.state ^ 0xa31047u};
    Random seaSeed{random.state ^ 0xc96a12d5u};
    Scatter outcrop{.mesh = mesh, .rng = {random.state ^ 0x9a8b1c42u}};
    Scatter scrub{.mesh = mesh, .rng = {random.state ^ 0xf01abcu}};
    for (int j = 0; j < samplesPerSide; j++) {
        for (int i = 0; i < samplesPerSide; i++) {
            const float x = corner.x + (i + random()) * (steps * spacing / samplesPerSide);
            const float y = corner.y + (j + random()) * (steps * spacing / samplesPerSide);
            const float z = Ground::bedAt(x, y);
            if (z < 0.17f) {
                if (!locate({.x = x, .y = y}).valid()) {
                    continue;
                }
                const float field = waves::seaNoise(1.11f * x + 3, 0.92f * y);
                const float vitality = waves::rampWater(-0.50f, 0.04f, z);
                if (const float coverage =
                        0.016f + (0.16f + 0.28f * vitality) * waves::rampWater(0.38f, 0.76f, field);
                    seaSeed() < coverage) {
                    const float extent = 0.052f + 0.146f * seaSeed();
                    outcrop.reef(x, y, extent, vitality);
                }
                continue;
            }
            const float forest = waves::seaNoise(0.77f * x + 12, 0.77f * y + 7);
            if (const float crag = waves::seaNoise(0.84f * x + 43, 0.84f * y + 16);
                z > 0.918f && forest > 0.4f && random() < (forest - 0.39f) * 2.34f && crag < 0.73f) {
                scatter.tree(x, y, z, 0.17f + random() * 0.28f + 0.24f * (forest - 0.4f));
                for (int k = 0; k < 6; k++) {
                    const float a = x + 0.59f * (detail() - 0.5f);
                    const float b = y + 0.59f * (detail() - 0.5f);
                    const float h = Ground::bedAt(a, b);
                    const float r = 0.027f + 0.071f * detail();
                    if (h > 0.81f) {
                        const auto shade =
                            mix({.r = 59, .g = 87, .b = 48}, {.r = 144, .g = 158, .b = 78}, detail());
                        const float height = r * (0.52f + detail() * 0.68f);
                        scrub.addShape({.center = {.x = a, .y = b, .z = h + 0.024f},
                                        .radii = {.x = r, .y = 0.87f * r, .z = height},
                                        .color = shade,
                                        .material = Material::leaf,
                                        .sides = 5});
                    }
                }
            } else if (z > 0.52f && z < 0.99f &&
                       random() < 0.022f + waves::rampWater(0.53f, 0.84f, crag) * 0.49f) {
                scatter.rocks(x, y, 0.035f + random() * 0.274f * crag);
            } else if (z > 0.93f && crag > 0.71f && random() < 0.21f) {
                scatter.rocks(x, y, 0.13f + 0.27f * random());
            } else if (z < 0.59f && crag > 0.61f && random() < 0.29f) {
                scatter.rocks(x, y, 0.045f + random() * 0.095f);
            }
        }
    }
}
} // namespace ge::coast
