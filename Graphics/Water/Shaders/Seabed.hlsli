// Light networks fade under deep water. The larger patches of seagrass
// and sand are fixed to the bed and refracted separately.
inline float seabedLight(float x, float y, float sec, float depth, float detail) {
    float warp = seaNoise(x * 1.48f + sec * 0.055f, y * 1.7f);
    float a = seaNoise(4.2f * x + warp + sec * 0.062f, 4.35f * y + sin(x * 2.7f + sec * 0.37f));
    float b = seaNoise(4.75f * x - sec * 0.105f, 3.8f * y + 0.16f * sec);
    float lace = 1.0f - rampWater(0.0f, 0.064f, abs(a - b));
    return detail * lace * lace * rampWater(0.01f, 0.12f, depth) * (1.0f - rampWater(0.16f, 0.48f, depth));
}

// Boost the crown silhouette and break up the faces of mineral outcrops.
inline float surfaceDetail(float x, float y, float z, float mat) {
    float rough = seaNoise(x * 34.0f + z * 13.0f, y * 34.0f - z * 23.0f) - 0.5f;
    float fine = seaNoise(x * 78.0f - z * 52.0f, y * 78.0f + z * 89.0f) - 0.5f;
    if (mat > 1.5f) {
        return 1.0f + 0.51f * rough + 0.49f * fine;
    }
    float strata = seaNoise(10.0f * x + 14.0f * z, 10.0f * y - 23.0f * z) - 0.5f;
    return 1.0f + 0.24f * rough + 0.18f * fine + 0.32f * strata;
}

// A zero alpha marks empty screen space. The bed includes negative world Z.
inline float packBedDepth(float depth) {
    return 1.0f - clamp(depth, 0.0f, 2.38f) / 2.5f;
}

inline float unpackBedDepth(float a) {
    return 2.5f * (1.0f - a);
}

struct BottomRGB {
    float r, g, b;
};

// Inspection removes the wave surface but keeps underwater illumination.
// All colour inputs are normalized. Rays and the moving light net are in world space.
inline BottomRGB inspectFloor(float r, float g, float b, float x, float y, float depth, float seconds) {
    float z = clamp(depth, 0.0f, 2.0f);
    float d = rampWater(0.28f, 1.86f, z);
    float slope = x + 0.36f * y - 0.54f * z;
    float bands = seaNoise(2.1f * slope + 0.072f * seconds, 0.27f * y + 0.13f * z);
    float shafts =
        0.37f * bands + 0.63f * seaNoise(0.71f * slope - 0.044f * seconds, 0.28f * x + 0.07f * seconds);
    float caustic = seabedLight(x * 0.66f + z * 0.26f, y * 0.66f, seconds * 0.82f, z * 0.235f, 1.0f);
    float sun = (0.75f + 0.39f * shafts + 0.16f * caustic) * (1.0f - 0.27f * d);
    float haze = 0.038f + 0.065f * shafts;
    BottomRGB o;
    o.r = r * sun * (0.81f - 0.50f * d) + 0.012f;
    o.g = g * sun * (1.01f - 0.23f * d) + haze;
    o.b = b * sun * 1.015f + 0.092f + 0.063f * shafts + 0.045f * d;
    return o;
}
