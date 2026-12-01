#include "monst.h"
#include "game.h"
const Species SPECIES[SP_COUNT] = {
    [SP_JACKAL] = { "jackal",    'd', CLR_BROWN,  0, 12,  7, 1, 2, 0,                     "bites", 300, 250, 0 },
    [SP_RAT]    = { "sewer rat", 'r', CLR_BROWN,  0, 12,  7, 1, 3, 0,                     "bites",  20,  30, 1 },
    [SP_NEWT]   = { "newt",      ':', CLR_YELLOW, 0,  6,  8, 1, 3, 0,                     "bites",  10,  20, 1 },
    [SP_GNOME]  = { "gnome",     'G', CLR_BROWN,  1,  6, 10, 1, 6, MF_DOORS | MF_WEAPON,  "hits",  650, 100, 0 },
    [SP_BAT]    = { "cave bat",  'B', CLR_RED,    0, 22,  8, 1, 4, MF_ERRATIC,            "bites",  30,  20, 1 },
};
/* experience for a kill: 1 + level^2, +3/+5 for speed over 12/18, +5 for a weapon attack */
int species_xp(int sp) {
    const Species *s = &SPECIES[sp];
    int xp = 1 + s->lvl * s->lvl;
    if (s->speed > 12) xp += s->speed > 18 ? 5 : 3;
    if (s->flags & MF_WEAPON) xp += 5;
    return xp;
}
