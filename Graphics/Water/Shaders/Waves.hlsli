// Functions in this directory compile as both HLSL and C++.
inline float rampWater(float a, float b, float value) {
    float u = clamp((value - a) / (b - a), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

inline float seaHash(int x, int y) {
    uint n = uint(x) * 0x9E3779B1u + uint(y) * 0x85EBCA77u;
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return float((n ^ (n >> 16)) & 65535u) / 65535.0f;
}

inline float seaNoise(float x, float y) {
    int i = int(floor(x));
    int j = int(floor(y));
    float u = x - float(i);
    float v = y - float(j);
    u = u * u * (3.0f - 2.0f * u);
    v = v * v * (3.0f - 2.0f * v);
    float a = seaHash(i, j);
    float b = seaHash(i + 1, j);
    float c = seaHash(i, j + 1);
    float d = seaHash(i + 1, j + 1);
    return (a + u * (b - a)) * (1.0f - v) + (c + u * (d - c)) * v;
}

struct SeaOffset {
    float x, y, z;
};

inline SeaOffset displacement(float x, float y, float sec, float depth) {
    float fade = rampWater(0.035f, 0.61f, depth);
    float swash = 0.0f;
    if (abs(depth) < 0.17f) {
        float phase = 1.27f * sec + 5.4f * seaNoise(0.69f * x + 11.0f, 0.74f * y) +
                      0.69f * sin(2.5f * x + y + 0.57f * sec);
        swash = 0.016f * sin(phase) * (1.0f - rampWater(0.012f, 0.17f, abs(depth)));
    }
    x *= 0.66f;
    y *= 0.66f;
    sec *= 0.53f;
    float a = 0.92f * x + 1.26f * y - 1.11f * sec;
    float b = -1.85f * x + 1.18f * y - 1.46f * sec + 1.9f;
    float c = 1.47f * x + 2.86f * y - 1.84f * sec + 0.55f;
    SeaOffset o;
    o.x = fade * (0.010f * cos(a) - 0.008f * cos(b) + 0.003f * cos(c));
    o.y = fade * (0.014f * cos(a) + 0.005f * cos(b) + 0.006f * cos(c));
    o.z = fade * (0.024f * sin(a) + 0.014f * sin(b) + 0.008f * sin(c));
    // Shorter, crossing components. Total vertical amplitude <= 0.053.
    float d = -2.73f * x - 1.6f * y - 1.77f * sec;
    float e = 3.64f * x - 0.85f * y - 2.06f * sec + 2.7f;
    float f = -1.24f * x + 4.12f * y - 2.21f * sec;
    float g = 2.92f * x + 3.99f * y - 2.43f * sec + 1.3f;
    float h = -4.85f * x + 2.45f * y - 2.52f * sec;
    o.x += fade *
           (-0.0013f * cos(d) + 0.0012f * cos(e) - 0.0003f * cos(f) + 0.0004f * cos(g) - 0.00045f * cos(h));
    o.y += fade *
           (-0.00076f * cos(d) - 0.00028f * cos(e) + 0.001f * cos(f) + 0.00055f * cos(g) + 0.00023f * cos(h));
    o.z +=
        fade * (0.002f * sin(d) + 0.0018f * sin(e) + 0.0014f * sin(f) + 0.001f * sin(g) + 0.0008f * sin(h));
    o.z = o.z * 0.68f + swash;
    return o;
}

inline float swell(float x, float y, float sec, float depth) {
    return displacement(x, y, sec, depth).z;
}
