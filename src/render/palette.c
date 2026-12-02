#include "palette.h"
#include "tiles.h"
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
    /* outdoors */
    [M_SKY]     = { RGB(72,100,158),  RGB(110,148,204), RGB(162,194,232), RGB(236,240,244) },
    [M_GRASS]   = { RGB(34,58,26),    RGB(60,96,38),    RGB(96,138,52),   RGB(156,182,84) },
    [M_DIRT]    = { RGB(72,52,34),    RGB(120,90,58),   RGB(168,130,86),  RGB(208,174,122) },
    [M_WATER]   = { RGB(26,46,92),    RGB(42,82,150),   RGB(84,132,200),  RGB(196,222,244) },
    [M_LEAF]    = { RGB(24,52,24),    RGB(46,90,36),    RGB(84,136,52),   RGB(156,192,92) },
    [M_PLASTER] = { RGB(92,82,66),    RGB(152,138,110), RGB(206,192,158), RGB(240,232,204) },
    [M_MOUNT]   = { RGB(62,64,84),    RGB(102,106,132), RGB(152,156,180), RGB(238,240,246) },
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
    static const int TILE_LEVEL[3] = { 256, 184, 123 };   /* full, about 72% and 48% */
    for (int lv = 0; lv < 3; lv++) for (int i = 0; i < TILE_NCOL; i++) {
        uint32_t c = TILE_RGB[i], o = 0;
        for (int sh = 0; sh < 24; sh += 8) o |= (((c >> sh & 255) * TILE_LEVEL[lv]) >> 8) << sh;
        pal[TILE_BASE + lv * 32 + i] = o;
    }
    for (int m = 0; m < M_COUNT; m++) {
        pal[RAMP_BASE + m * 5] = INK;
        for (int s = 0; s < 4; s++) pal[RAMP_BASE + m * 5 + 1 + s] = RAMPS[m][s];
    }
}

static const uint32_t THEME_RAMPS[THEME_COUNT][3][4] = {
    { { RGB(52,40,38),  RGB(104,84,70),  RGB(168,140,108), RGB(226,204,164) },    /* sandstone */
      { RGB(44,36,34),  RGB(88,74,62),   RGB(140,120,96),  RGB(196,176,140) },
      { RGB(30,26,30),  RGB(60,52,54),   RGB(100,88,84),   RGB(150,134,120) } },
    { { RGB(44,44,50),  RGB(88,90,98),   RGB(140,142,148), RGB(200,202,204) },    /* granite */
      { RGB(38,38,44),  RGB(74,76,84),   RGB(116,118,124), RGB(170,170,172) },
      { RGB(26,26,32),  RGB(52,52,60),   RGB(86,88,96),    RGB(130,132,138) } },
    { { RGB(38,44,34),  RGB(78,90,66),   RGB(128,138,104), RGB(186,192,152) },    /* mossy */
      { RGB(34,38,30),  RGB(68,76,58),   RGB(110,116,88),  RGB(160,164,128) },
      { RGB(24,28,24),  RGB(48,56,46),   RGB(80,88,72),    RGB(120,126,104) } },
    { { RGB(60,30,26),  RGB(116,58,44),  RGB(170,96,70),   RGB(222,156,120) },    /* brick */
      { RGB(46,36,32),  RGB(90,72,60),   RGB(138,114,92),  RGB(190,166,134) },
      { RGB(32,24,24),  RGB(62,48,46),   RGB(100,82,76),   RGB(148,124,110) } },
};
void palette_theme(uint32_t pal[256], int theme) {
    static const int mats[3] = { M_STONE, M_FLOOR, M_CEIL };
    if (theme < 0 || theme >= THEME_COUNT) theme = 0;
    for (int k = 0; k < 3; k++) for (int s = 0; s < 4; s++)
    {   /* blend a quarter back towards sandstone so the looks stay in one family */
        uint32_t a = THEME_RAMPS[theme][k][s], b = THEME_RAMPS[0][k][s], c = 0;
        for (int sh = 0; sh < 24; sh += 8) c |= (uint32_t)((((a >> sh) & 255) * 3 + ((b >> sh) & 255)) / 4) << sh;
        pal[RAMP_BASE + mats[k] * 5 + 1 + s] = c;
    }
}
