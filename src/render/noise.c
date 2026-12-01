#include "noise.h"
#include <math.h>
#include <stdint.h>

float hash3(int a, int b, int c) {
    uint32_t n = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
    n ^= n >> 13; n *= 1274126177u; n ^= n >> 16;
    return (float)(n & 0xffffu) / 65535.0f;
}
static float lattice(int x, int y) { return hash3(x & 255, y & 255, 77); }
float vnoise(float x, float y) {
    float fx0 = floorf(x), fy0 = floorf(y);
    int xi = (int)fx0, yi = (int)fy0;
    float fx = x - fx0, fy = y - fy0;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = lattice(xi, yi), b = lattice(xi + 1, yi), c = lattice(xi, yi + 1), d = lattice(xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm(float x, float y, int oct) {
    float s = 0, amp = 0.5f, tot = 0, sc = 1;
    for (int i = 0; i < oct; i++) {
        s += amp * vnoise(x * sc + i * 17.3f, y * sc + i * 9.1f);
        tot += amp; amp *= 0.5f; sc *= 2;
    }
    return s / tot;
}
