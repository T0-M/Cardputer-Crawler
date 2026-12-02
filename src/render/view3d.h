#ifndef VIEW3D_H
#define VIEW3D_H
#include "render.h"
void view3d_draw(const Game *g, uint8_t fb[SCR_H][SCR_W], int view_w);
/* where a billboard of height h (in squares) on square (mx,my) lands on screen;
   returns 0 if it is behind the camera */
int view3d_project(const Game *g, int view_w, int mx, int my, float h, float *x0, float *y0, float *w, float *ht);
/* which look (palette.h THEME_*) a level has: level 1 is always sandstone,
   deeper levels pick one from the seed, never the same as the level above */
int view3d_theme(const Game *g);
#endif
