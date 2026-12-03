#include "rng.h"
static uint64_t S = 0x9E3779B97F4A7C15ull;
void rng_seed(uint64_t seed) { S = seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull; if (!S) S = 1; }
uint64_t rng_state(void) { return S; }
static uint64_t next(void) {          /* splitmix64 */
    uint64_t z = (S += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
int rn2(int x) { return x <= 0 ? 0 : (int)(next() % (uint64_t)x); }
int rnd(int x) { return x <= 0 ? 1 : rn2(x) + 1; }
int dice(int n, int x) { int t = 0; for (int i = 0; i < n; i++) t += rnd(x); return t; }
void rng_set_state(uint64_t s) { S = s ? s : 1; }
