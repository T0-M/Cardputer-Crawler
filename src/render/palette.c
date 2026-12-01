#include "palette.h"
#define RGB(r,g,b) (((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
static const uint32_t INK = RGB(12, 8, 10);
static const uint32_t RAMPS[M_COUNT][4] = {
    [M_STONE] = { RGB(52,40,38),  RGB(104,84,70),  RGB(168,140,108), RGB(226,204,164) },
    [M_FLOOR] = { RGB(44,36,34),  RGB(88,74,62),   RGB(140,120,96),  RGB(196,176,140) },
    [M_CEIL]  = { RGB(30,26,30),  RGB(60,52,54),   RGB(100,88,84),   RGB(150,134,120) },
    [M_WOOD]  = { RGB(62,34,20),  RGB(118,70,34),  RGB(170,112,56),  RGB(220,170,100) },
    [M_IRON]  = { RGB(44,44,52),  RGB(92,92,104),  RGB(150,146,150), RGB(230,214,160) },
    /* letter colours, in CLR_* order */
    [M_LETTER0 + 0] = { RGB(92,62,20),  RGB(160,116,40), RGB(214,170,70),  RGB(246,216,130) }, /* brown */
    [M_LETTER0 + 1] = { RGB(90,20,16),  RGB(150,36,24),  RGB(206,64,40),   RGB(244,140,100) }, /* red */
    [M_LETTER0 + 2] = { RGB(36,44,96),  RGB(64,96,170),  RGB(110,160,214), RGB(214,236,250) }, /* blue */
    [M_LETTER0 + 3] = { RGB(30,60,30),  RGB(60,110,50),  RGB(110,160,70),  RGB(180,210,120) }, /* green */
    [M_LETTER0 + 4] = { RGB(60,60,66),  RGB(110,110,118),RGB(170,168,170), RGB(230,226,220) }, /* grey */
    [M_LETTER0 + 5] = { RGB(110,80,10), RGB(190,150,30), RGB(236,200,70),  RGB(255,240,160) }, /* yellow */
    [M_LETTER0 + 6] = { RGB(70,20,60),  RGB(130,50,120), RGB(190,90,170),  RGB(240,170,220) }, /* magenta */
};
void palette_build(uint32_t pal[256]) {
    for (int i = 0; i < 256; i++) pal[i] = INK;
    pal[PAL_INK] = INK;            pal[PAL_TXT] = RGB(226,206,166); pal[PAL_DIM] = RGB(120,100,80);
    pal[PAL_RED] = RGB(220,64,40); pal[PAL_GOLD] = RGB(236,186,80); pal[PAL_WHITE] = RGB(240,232,210);
    pal[PAL_MAPINK] = RGB(40,26,18); pal[PAL_REDINK] = RGB(150,36,24); pal[PAL_DOOR] = RGB(140,86,40);
    pal[PAL_BLUEINK] = RGB(40,70,140);
    pal[PAL_PARCH0 + 0] = RGB(110,86,60);  pal[PAL_PARCH0 + 1] = RGB(150,120,84);
    pal[PAL_PARCH0 + 2] = RGB(186,156,112); pal[PAL_PARCH0 + 3] = RGB(214,190,146);
    pal[PAL_PARCH0 + 4] = RGB(232,214,176);
    for (int m = 0; m < M_COUNT; m++) {
        pal[RAMP_BASE + m * 5] = INK;
        for (int s = 0; s < 4; s++) pal[RAMP_BASE + m * 5 + 1 + s] = RAMPS[m][s];
    }
}
