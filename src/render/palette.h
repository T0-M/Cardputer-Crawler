/* render/palette.h - fixed 256-colour palette: UI colours plus a 5-step ramp per material. */
#ifndef PALETTE_H
#define PALETTE_H
#include <stdint.h>
enum { PAL_INK, PAL_TXT, PAL_DIM, PAL_RED, PAL_GOLD, PAL_WHITE, PAL_MAPINK, PAL_REDINK,
       PAL_DOOR, PAL_BLUEINK, PAL_PARCH0 /* ..PAL_PARCH0+4 */ };
enum { M_STONE, M_FLOOR, M_CEIL, M_WOOD, M_IRON, M_LETTER0 /* + CLR_* */,
       M_SKY = M_LETTER0 + 7, M_GRASS, M_DIRT, M_WATER, M_LEAF, M_PLASTER, M_MOUNT, M_COUNT };
#define RAMP_BASE 32
/* creature tile colours (tiles.h) at three brightnesses: TILE_BASE + level * 32 + colour */
#define TILE_BASE 160
static inline uint8_t pal_ramp(int mat, int step) { return (uint8_t)(RAMP_BASE + mat * 5 + step); }
void palette_build(uint32_t pal[256]);
/* level look: 0 sandstone, 1 granite, 2 mossy, 3 brick. Swaps the stone, floor and ceiling ramps */
#define THEME_COUNT 4
void palette_theme(uint32_t pal[256], int theme);
#endif
