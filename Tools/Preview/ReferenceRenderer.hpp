#pragma once
#include "Graphics/Coast/Surface.hpp"
#include "Graphics/DrawPlan.hpp"
#include "Graphics/Mesh.hpp"
#include "Tools/Preview/Sampling.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace ge::preview {
using coast::Colour;
using coast::mix;

struct ScreenVertex {
    float x, y, z;
    Point world;
};

struct Sample {
    Colour color;
    float alpha;
};

struct Frame {
    int width, height;
    std::vector<Sample> samples;
    std::vector<float> z;

    Frame(int pixelWidth, int pixelHeight)
        : width(pixelWidth), height(pixelHeight), samples(width * height), z(width * height, -10) {}

    [[nodiscard]] Sample lookup(float x, float y) const {
        x = std::clamp(x, 0.0f, width - 1.001f);
        y = std::clamp(y, 0.0f, height - 1.001f);
        int start = int(y) * width + int(x);
        auto blend = [](Sample a, Sample b, float f) {
            return Sample{mix(a.color, b.color, f), a.alpha + (b.alpha - a.alpha) * f};
        };
        return blend(blend(samples[start], samples[start + 1], x - int(x)),
                     blend(samples[start + width], samples[start + width + 1], x - int(x)),
                     y - int(y));
    }
};

class ReferenceRenderer {
    const Ground& mesh = groundMesh();
    const DrawPlan plan{mesh};
    const coast::Atlas& surface = coast::atlas();
    ripple::Tile large = ripple::make(0), small = ripple::make(1);
    int width, height;
    View view;
    Frame mirror, bed, water;
    std::vector<ScreenVertex> projectedVertices;
    std::vector<unsigned char> rgbBytes;
    std::vector<unsigned> lastProjection;
    unsigned projectionId = 0;
    static constexpr int stripeHeight = 32;
    std::vector<std::vector<Index>> stripes;

    [[nodiscard]] ScreenVertex project(Index index, Pass pass) {
        if (lastProjection[index] != projectionId) {
            lastProjection[index] = projectionId;
            auto a = mesh.vertices[index];
            Point q = a.point();
            float z = a.z;
            if (pass == Pass::Water) {
                auto m = waves::displacement(q.x, q.y, view.seconds, seaZ - a.z);
                q.x += m.x;
                q.y += m.y;
                z = seaZ + m.z;
            }
            if (pass == Pass::Reflection) {
                z = 2 * seaZ - z;
            }
            auto p = view.project(q, z);
            projectedVertices[index] = {(1 + p.x) * width * 0.5f - 0.5f,
                                        (1 - p.y) * height * 0.5f - 0.5f,
                                        z,
                                        q};
        }
        return projectedVertices[index];
    }

    void binTriangles(Pass pass) {
        // Transform only referenced vertices and bin triangles in index
        // order. Each worker exclusively owns the pixels in its row range.
        if (++projectionId == 0) {
            std::fill(lastProjection.begin(), lastProjection.end(), 0);
            projectionId = 1;
        }
        for (auto& bin : stripes) {
            bin.clear();
        }
        plan.visit(view, pass, [&](DrawRange range) {
            for (Index k = range.first; k < range.first + range.count; k += 3) {
                auto a = project(mesh.indices[k], pass);
                auto b = project(mesh.indices[k + 1], pass);
                auto c = project(mesh.indices[k + 2], pass);
                if (std::max({a.x, b.x, c.x}) < 0 || std::min({a.x, b.x, c.x}) >= width) {
                    continue;
                }
                int top = std::max(0, int(std::min({a.y, b.y, c.y})));
                int bottom = std::min(height - 1, int(std::max({a.y, b.y, c.y})));
                if (bottom < top) {
                    continue;
                }
                for (int j = top / stripeHeight; j <= bottom / stripeHeight; j++) {
                    stripes[j].push_back(k);
                }
            }
        });
    }

    template <class Shader>
    void rasterizeTriangle(Frame& frame, Pass pass, Index k, int stripe, const Shader& shade) const {
        Index ia = mesh.indices[k];
        Index ib = mesh.indices[k + 1];
        Index ic = mesh.indices[k + 2];
        auto a = projectedVertices[ia];
        auto b = projectedVertices[ib];
        auto c = projectedVertices[ic];
        int x0 = std::max(0, int(std::min({a.x, b.x, c.x})));
        int x1 = std::min(width - 1, int(std::max({a.x, b.x, c.x})));
        int y0 = std::max(stripe * stripeHeight, int(std::min({a.y, b.y, c.y})));
        int y1 = std::min({height - 1, (stripe + 1) * stripeHeight - 1, int(std::max({a.y, b.y, c.y}))});
        float det = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(det) < 0.000001f) {
            return;
        }
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                float u = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / det;
                float t = ((y - a.y) * (b.x - a.x) - (x - a.x) * (b.y - a.y)) / det;
                float l = 1 - u - t;
                if (u < -0.00001f || t < -0.00001f || l < -0.00001f) {
                    continue;
                }
                float z = l * a.z + u * b.z + t * c.z;
                int idx = y * width + x;
                if (z <= frame.z[idx] || (pass == Pass::Reflection && z > seaZ)) {
                    continue;
                }
                Point q{l * a.world.x + u * b.world.x + t * c.world.x,
                        l * a.world.y + u * b.world.y + t * c.world.y};
                if (!locate(q).valid()) {
                    continue;
                }
                if (pass == Pass::Terrain && view.inspectBed < 0.5f && seaZ - z > 0.45f) {
                    float shift = view.cosPitch * (seaZ - z) / view.sinPitch;
                    if (!locate({q.x + view.sinYaw * shift, q.y + view.cosYaw * shift}).valid()) {
                        continue;
                    }
                }
                frame.z[idx] = z;
                shade(idx, q, z, ia, ib, ic, l, u, t);
            }
        }
    }

    template <class Shader> void rasterize(Frame& frame, Pass pass, const Shader& shade) {
        binTriangles(pass);
        int count = int(stripes.size());
#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic, 1)
#endif
        for (int j = 0; j < count; j++) {

            for (Index index : stripes[j]) {
                rasterizeTriangle(frame, pass, index, j, shade);
            }
        }
    }

    void drawTerrain(Frame& frame, Pass pass) {
        if (pass == Pass::Terrain) {
            std::fill(frame.samples.begin(),
                      frame.samples.end(),
                      Sample{{25, 49, 81}, waves::packBedDepth(1.37f)});
        }
        rasterize(frame,
                  pass,
                  [&](int i, Point q, float z, Index a, Index b, Index c, float l, float u, float t) {
                      if (pass == Pass::Reflection) {
                          z = 2 * seaZ - z;
                      }
                      auto rgb = [&](Index index) {
                          auto tint = surface.lighting[index - groundCount];
                          return Colour{float(tint.r), float(tint.g), float(tint.b)};
                      };
                      auto material = mesh.vertices[a].tint.material;
                      Colour col = material ? (rgb(a) * l + rgb(b) * u + rgb(c) * t) *
                                                  waves::surfaceDetail(q.x, q.y, z, material)
                                            : surface.sample(q.x, q.y);
                      frame.samples[i] = {col,
                                          pass == Pass::Reflection ? 1.0f : waves::packBedDepth(seaZ - z)};
                  });
    }

    [[nodiscard]] Colour shadeWater(int i, float depth, Point q) const {
        int x = i % width;
        int y = i / width;
        depth = waves::localDepth(depth, waves::unpackBedDepth(bed.samples[i].alpha));
        float px = 2 / (height * view.scaleY * view.sinPitch);
        auto uv = waves::rippleUV(q.x, q.y, view.seconds);
        auto a = sampleNormal(large, uv.u, uv.v);
        auto b = sampleNormal(small, uv.s, uv.t);
        float gain = view.normalGain * waves::rampWater(0, 0.14f, depth);
        float nx = (a.x * waves::macroWeight(px) + b.x * waves::microWeight(px)) * gain;
        float ny = (a.y * waves::macroWeight(px) + b.y * waves::microWeight(px)) * gain;
        auto m = waves::shadeSea(q.x,
                                 q.y,
                                 view.seconds,
                                 depth,
                                 view.sinYaw * view.cosPitch,
                                 view.cosYaw * view.cosPitch,
                                 view.sinPitch,
                                 px,
                                 view.surfGain,
                                 view.sunGain,
                                 view.density,
                                 nx,
                                 ny);
        Colour col{255 * m.r, 255 * m.g, 255 * m.b};
        float dx = width * view.scaleX * (view.cosYaw * nx - view.sinYaw * ny);
        float dy = height * view.scaleY * view.sinPitch * (view.sinYaw * nx + view.cosYaw * ny);
        if (m.a < 0.999f) {
            float sx = x + dx * std::min(depth, 1.0f) * view.distortion * 0.85f;
            float sy = y + dy * std::min(depth, 1.0f) * view.distortion * 0.85f;
            auto ground = bed.samples[i];
            auto bent = bed.lookup(sx, sy);
            float valid = waves::rampWater(0.01f, 0.08f, waves::unpackBedDepth(bent.alpha)) *
                          (1 - waves::rampWater(0.065f,
                                                0.18f,
                                                std::abs(waves::unpackBedDepth(bent.alpha) -
                                                         waves::unpackBedDepth(ground.alpha))));
            if (sx < 0 || sy < 0 || sx >= width || sy >= height) {
                valid = 0;
            }
            col = mix(mix(ground.color, bent.color, valid), col, m.a);
        }
        auto refl = mirror.lookup(x + dx * 0.33f, y + dy * 0.69f);
        return mix(col, refl.color, waves::reflectedWeight(view.sinPitch, depth, refl.alpha));
    }

  public:
    ReferenceRenderer(int pixelWidth, int pixelHeight, Camera cam)
        : width(pixelWidth), height(pixelHeight), view(cam, width, height), mirror(width, height),
          bed(width, height), water(width, height), projectedVertices(mesh.vertices.size()),
          rgbBytes(width * height * 3), lastProjection(projectedVertices.size()),
          stripes((height + stripeHeight - 1) / stripeHeight) {
        if (view.inspectBed < 0.5f) {
            drawTerrain(mirror, Pass::Reflection);
        }
        drawTerrain(bed, Pass::Terrain);
    }

    void move(Camera cam) {
        view = View(cam, width, height);
        std::fill(bed.z.begin(), bed.z.end(), -10.0f);
        if (view.inspectBed < 0.5f) {
            std::fill(mirror.z.begin(), mirror.z.end(), -10.0f);
            std::fill(mirror.samples.begin(), mirror.samples.end(), Sample{});
            drawTerrain(mirror, Pass::Reflection);
        }
        drawTerrain(bed, Pass::Terrain);
    }

    void draw(float sec) {
        view.seconds = sec;
        if (view.inspectBed < 0.5f) {
            water.z = bed.z;
            rasterize(water,
                      Pass::Water,
                      [&](int i, Point q, float z, Index a, Index b, Index c, float l, float u, float t) {
                          water.samples[i] = {{q.x,
                                               q.y,
                                               z - (l * mesh.vertices[a].z + u * mesh.vertices[b].z +
                                                    t * mesh.vertices[c].z)},
                                              1};
                      });
        }
#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic, 2048)
#endif
        for (int i = 0; i < width * height; i++) {
            Colour col = bed.samples[i].color;
            if (view.inspectBed > 0.5f && bed.z[i] > -9.0f && bed.z[i] < seaZ) {
                float depth = seaZ - bed.z[i];
                auto base = view.offset((i % width + 0.5f) * 2.0f / width - 1.0f,
                                        1.0f - (i / width + 0.5f) * 2.0f / height);
                float shift = view.cosPitch * bed.z[i] / view.sinPitch;
                auto o = waves::inspectFloor(col.r / 255,
                                             col.g / 255,
                                             col.b / 255,
                                             base.x + view.focusX + view.sinYaw * shift,
                                             base.y + view.focusY + view.cosYaw * shift,
                                             depth,
                                             sec);
                col = mix(col, {255 * o.r, 255 * o.g, 255 * o.b}, waves::rampWater(0, 0.13f, depth));
            } else if (view.inspectBed < 0.5f && water.z[i] > bed.z[i]) {
                auto data = water.samples[i].color;
                col = shadeWater(i, data.b, {data.r, data.g});
            }
            if ((view.inspectBed > 0.5f ? bed.z[i] : water.z[i]) < -9.0f) {
                col = {16, 30, 46};
            } else {
                float air = waves::seaHaze((i / width + 0.5f) / height, view.sinPitch);
                col = mix(col, {157, 185, 217}, air);
            }
            rgbBytes[3 * i] = coast::channel(col.r);
            rgbBytes[3 * i + 1] = coast::channel(col.g);
            rgbBytes[3 * i + 2] = coast::channel(col.b);
        }
        if (std::fwrite(rgbBytes.data(), 1, rgbBytes.size(), stdout) != rgbBytes.size()) {
            throw std::runtime_error("Failed to write RGB frame");
        }
    }
};
} // namespace ge::preview
