/* render/noise.h - deterministic hash and value noise for procedural textures. */
#ifndef NOISE_H
#define NOISE_H
float hash3(int a, int b, int c);          /* 0..1 */
float vnoise(float x, float y);            /* 0..1, smooth */
float fbm(float x, float y, int octaves);  /* 0..1 */
#endif
