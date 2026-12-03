/* core/rng.h - seeded deterministic RNG with NetHack-style helpers (our own implementation). */
#ifndef RNG_H
#define RNG_H
#include <stdint.h>
void rng_seed(uint64_t seed);
uint64_t rng_state(void);
void rng_set_state(uint64_t s);   /* put back a state from rng_state (restoring a save) */
int rn2(int x);          /* 0 .. x-1 (x <= 0 returns 0) */
int rnd(int x);          /* 1 .. x */
int dice(int n, int x);  /* n dice of x sides: NetHack's d(n,x) */
#define rn1(x, y) (rn2(x) + (y))   /* y .. y+x-1 */
#endif
