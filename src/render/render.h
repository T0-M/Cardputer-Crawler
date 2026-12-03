/* render/render.h - draws the game into a palette-indexed 320x170 framebuffer. */
#ifndef RENDER_H
#define RENDER_H
#include <stdint.h>
#include "../core/game.h"

#define SCR_W 320
#define SCR_H 170
#define VIEW_Y 10
#define VIEW_H 132

void render_init(void);
/* creatures in the 3D view: 0 = tiles (default), 1 = NetHack-style letters ("ascii").
   Items are always letters. */
extern int render_ascii_creatures;
void render_frame(const Game *g, uint8_t fb[SCR_H][SCR_W]);
const uint32_t *render_palette(void);
/* hit animations for the last input: how many frames, and draw frame i over a rendered frame */
int  render_fx_frames(const Game *g);
enum { FXP_FLY, FXP_BURST, FXP_SLASH, FXP_HURT };
int  render_fx_phase(const Game *g, int frame);     /* which effect frame i belongs to */
void render_fx(const Game *g, uint8_t fb[SCR_H][SCR_W], int frame);   /* 256 entries, 0xRRGGBB */
#endif
