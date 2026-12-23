struct SeaColor {
    float r, g, b, a;
};

// Input is a pair of simultaneously advected tangent-space slope fields.
struct SeaUV {
    float u, v, s, t;
};

inline SeaUV rippleUV(float x, float y, float sec) {
    SeaUV uv;
    float warp = 0.081f * (seaNoise(0.82f * x, 0.82f * y + 0.037f * sec) - 0.5f) +
                 0.23f * (seaNoise(0.31f * x + 15.0f, 0.31f * y - 0.023f * sec) - 0.5f);
    uv.u = 0.115f * x + 0.009f * y + 0.0085f * sec + warp * 0.45f;
    uv.v = 0.28f * y - 0.034f * x - 0.019f * sec + warp;
    uv.s = 0.245f * x - 0.055f * y - 0.014f * sec;
    uv.t = 0.67f * y + 0.166f * x - 0.035f * sec - 0.92f * warp;
    return uv;
}

inline float macroWeight(float footprint) {
    return 0.068f * (1.0f - rampWater(0.055f, 0.19f, footprint));
}

inline float microWeight(float footprint) {
    return 0.053f * (1.0f - rampWater(0.019f, 0.072f, footprint));
}

inline SeaColor shadeSea(float x,
                         float y,
                         float sec,
                         float depth,
                         float viewX,
                         float viewY,
                         float viewZ,
                         float footprint,
                         float surfGain,
                         float sunGain,
                         float density,
                         float mapX,
                         float mapY) {
    float detail = 1.0f - rampWater(0.014f, 0.073f, footprint);
    float patches = seaNoise(0.69f * x + 11.0f, 0.74f * y);
    float blueNoise = seaNoise(0.44f * x - 0.019f * sec, 0.39f * y + 0.027f * sec);
    float wave = sin(0.61f * x + 0.84f * y - 0.59f * sec);
    float swellSlope = cos(0.61f * x + 0.84f * y - 0.59f * sec);
    float nx = mapX * 0.67f - 0.011f * swellSlope + 0.009f * cos(-1.22f * x + 0.78f * y - 0.77f * sec + 1.9f);
    float ny = mapY - 0.015f * swellSlope - 0.012f * cos(0.97f * x + 1.89f * y - 0.975f * sec + 0.55f);
    float inv = 1.0f / sqrt(1.0f + nx * nx + ny * ny);
    float facing = clamp((nx * viewX + ny * viewY + viewZ) * inv, 0.0f, 1.0f);
    float sky = 0.024f + 0.73f * pow(1.0f - facing, 5.0f);
    float hx = viewX - 0.26f;
    float hy = viewY - 0.48f;
    float hz = viewZ + 0.838f;
    float sun = clamp((nx * hx + ny * hy + hz) * inv / sqrt(hx * hx + hy * hy + hz * hz), 0.0f, 1.0f);
    float glint =
        sunGain * (0.029f * pow(sun, 82.0f) + 0.31f * pow(sun, 2100.0f)) * (0.21f + 0.79f * blueNoise);
    float path = clamp(depth, 0.0f, 2.1f) * density / (0.76f + 0.24f * facing);
    float deep = rampWater(0.197f, 0.685f, path + 0.126f * (patches - 0.5f));
    float wind = seaNoise(1.48f * x + sec * 0.063f, 2.1f * y - 0.14f * sec);
    // Small glints live in broad bands of broken cloud, not on every normal.
    float flash = rampWater(0.028f, 0.098f, ny + 0.013f * wave);
    glint += sunGain * (0.074f + 0.236f * deep) * flash * flash * rampWater(0.33f, 0.78f, wind) *
             (0.35f + 0.65f * detail);
    float foam = 0.0f;
    float lace = 0.0f;
    if (depth < 0.18f) {
        foam = clamp(surfGain * breakingSurf(x, y, sec, depth, patches, detail), 0.0f, 0.9f);
    }
    if (depth < 0.48f) {
        lace = 0.031f * seabedLight(x, y, sec, depth, detail);
    }
    float redT = exp(-8.6f * path);
    float greenT = exp(-3.9f * path);
    float blueT = exp(-2.2f * path);
    float tone =
        0.077f * (blueNoise - 0.5f) + 0.011f * wave + 0.41f * ny + 0.125f * nx + 0.049f * (patches - 0.5f);
    float light = glint + 0.54f * sky + lace;
    float shelf = 1.0f - deep;
    SeaColor result;
    result.r = (0.105f + 0.039f * shelf + 0.106f * redT + 0.7f * tone + light) * (1.0f - foam) + 0.89f * foam;
    result.g =
        (0.202f + 0.223f * shelf + 0.225f * greenT + tone + 1.05f * light) * (1.0f - foam) + 0.95f * foam;
    result.b =
        (0.333f + 0.139f * shelf + 0.215f * blueT + tone + 1.13f * light) * (1.0f - foam) + 0.96f * foam;
    // Keep a small transmitted component on the outer shelf and ridges.
    // Deep troughs transmit much less light than submerged summits.
    float passage = (0.94f * greenT + 0.04f * redT) * (1.0f - deep) + 0.58f * deep * exp(-1.83f * path);
    float abyss = rampWater(0.68f, 1.83f, path);
    result.r -= 0.033f * abyss;
    result.g -= 0.066f * abyss;
    result.b -= 0.094f * abyss;
    result.a = clamp(1.0f - passage * (1.0f - foam) + glint, 0.0f, 1.0f);
    return result;
}

inline float localDepth(float bedDepth, float originDepth) {
    // Include submerged boulders when the captured surface is shallower.
    float shallow = bedDepth - 0.84f * clamp(bedDepth - originDepth, 0.0f, 0.33f) *
                                   (1.0f - rampWater(0.17f, 0.49f, bedDepth));
    float deep = bedDepth + 0.36f * clamp(originDepth - bedDepth, -0.45f, 0.45f);
    float blend = rampWater(0.43f, 0.74f, bedDepth);
    return clamp(shallow * (1.0f - blend) + deep * blend, 0.0f, 2.1f);
}

inline float seaHaze(float screenY, float viewZ) {
    float farSide = 1.0f - rampWater(0.0f, 0.84f, screenY);
    return (0.018f + 0.28f * (1.0f - viewZ)) * farSide * farSide;
}

inline float reflectedWeight(float viewZ, float depth, float coverage) {
    float grazing = 1.0f - viewZ;
    return coverage * (0.15f + 0.62f * grazing * grazing) * rampWater(0.0f, 0.051f, depth);
}
