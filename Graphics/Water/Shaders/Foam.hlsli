// Crests travel towards decreasing depth. Vary phase and coverage along
// the beach so that runs of white foam alternate with quiet wet sand.
inline float breakingSurf(float x, float y, float sec, float depth, float patchNoise, float detail) {
    float grain = seaNoise(19.0f * x + 0.48f * sec, 22.0f * y + 0.32f * sec);
    float pockets = seaNoise(3.2f * x - 0.09f * sec, 3.2f * y + 0.065f * sec);
    float band = depth + 0.041f * (pockets - 0.5f) + 0.036f * (grain - 0.5f) * detail;
    float run = 1.27f * sec + 5.4f * patchNoise + 0.69f * sin(2.5f * x + y + 0.57f * sec);
    float crest = rampWater(0.43f, 0.98f, sin(36.0f * band + run));
    float wash = (1.0f - rampWater(0.001f, 0.056f, band)) * (0.33f + 0.28f * sin(run));
    float foam = crest * (1.0f - rampWater(0.05f, 0.17f, band)) * 0.91f + wash;
    float spray = rampWater(0.12f, 0.72f, 0.61f * pockets + 0.39f * grain);
    float bubbles = rampWater(0.21f, 0.66f, grain + 0.25f * (pockets - 0.5f));
    return foam * (0.32f + 0.68f * spray) * (0.26f + 0.74f * bubbles) *
           (0.49f + 0.51f * rampWater(0.1f, 0.72f, patchNoise));
}
