/* core/monst.c - our monster table. Values are our own, chosen to give the early
   dungeon a NetHack-like feel; see docs/m4-dungeon.md. */
#include "monst.h"
#include "game.h"
#define M(nm, sy, cl, lv, sp, ac, n, d, fl, verb, cwt, nut, tiny, fq, gp, n2, d2, n3, d3) \
    { nm, sy, cl, lv, sp, ac, n, d, fl, verb, cwt, nut, tiny, fq, gp, n2, d2, n3, d3 }
const Species SPECIES[SP_COUNT] = {
    /*            name             sym  colour      lv spd ac  attack  flags                  verb      cwt  nut tiny fq group      2nd    3rd */
    [SP_JACKAL]      = M("jackal",       'd', CLR_BROWN,   0, 12,  7, 1, 2, 0,                    "bites",  300, 250, 0, 3, GRP_SMALL, 0,0, 0,0),
    [SP_RAT]         = M("sewer rat",    'r', CLR_BROWN,   0, 12,  7, 1, 3, 0,                    "bites",   20,  30, 1, 1, GRP_SMALL, 0,0, 0,0),
    [SP_NEWT]        = M("newt",         ':', CLR_YELLOW,  0,  6,  8, 1, 3, 0,                    "bites",   10,  20, 1, 5, GRP_NONE,  0,0, 0,0),
    [SP_GNOME]       = M("gnome",        'G', CLR_BROWN,   1,  6, 10, 1, 6, MF_DOORS | MF_WEAPON, "hits",   650, 100, 0, 1, GRP_SMALL, 0,0, 0,0),
    [SP_BAT]         = M("cave bat",     'B', CLR_RED,     0, 22,  8, 1, 4, MF_ERRATIC,           "bites",   30,  20, 1, 1, GRP_SMALL, 0,0, 0,0),
    [SP_FOX]         = M("fox",          'd', CLR_RED,     1, 10,  7, 1, 3, 0,                    "bites",  300, 250, 0, 1, GRP_NONE,  0,0, 0,0),
    [SP_KOBOLD]      = M("kobold",       'k', CLR_GREY,    0,  6, 10, 1, 4, MF_DOORS | MF_WEAPON, "hits",   400, 100, 0, 1, GRP_NONE,  0,0, 0,0),
    [SP_COYOTE]      = M("coyote",       'd', CLR_YELLOW,  1, 12,  7, 1, 3, 0,                    "bites",  300, 250, 0, 1, GRP_SMALL, 0,0, 0,0),
    [SP_GIANT_RAT]   = M("giant rat",    'r', CLR_GREY,    1, 10,  7, 1, 3, 0,                    "bites",   30,  30, 1, 2, GRP_SMALL, 0,0, 0,0),
    [SP_GECKO]       = M("gecko",        ':', CLR_GREEN,   1,  6,  8, 1, 3, 0,                    "bites",   10,  20, 1, 4, GRP_NONE,  0,0, 0,0),
    [SP_LARGE_KOBOLD]= M("large kobold", 'k', CLR_RED,     1,  6, 10, 2, 4, MF_DOORS | MF_WEAPON, "hits",   450, 150, 0, 1, GRP_NONE,  0,0, 0,0),
    [SP_HOBBIT]      = M("hobbit",       'h', CLR_GREEN,   1,  9, 10, 1, 6, MF_DOORS | MF_WEAPON, "hits",   500, 200, 0, 2, GRP_NONE,  0,0, 0,0),
    [SP_HILL_ORC]    = M("hill orc",     'o', CLR_YELLOW,  1,  9, 10, 1, 6, MF_DOORS | MF_WEAPON, "hits",  1000, 200, 0, 2, GRP_LARGE, 0,0, 0,0),
    [SP_GNOME_LORD]  = M("gnome lord",   'G', CLR_BLUE,    3,  8, 10, 1, 8, MF_DOORS | MF_WEAPON, "hits",   700, 120, 0, 2, GRP_NONE,  0,0, 0,0),
    [SP_GIANT_ANT]   = M("giant ant",    'a', CLR_BROWN,   2, 18,  3, 1, 4, 0,                    "bites",   10,  10, 1, 3, GRP_SMALL, 0,0, 0,0),
    [SP_DWARF]       = M("dwarf",        'h', CLR_RED,     2,  6, 10, 1, 8, MF_DOORS | MF_WEAPON, "hits",   900, 300, 0, 3, GRP_NONE,  0,0, 0,0),
    [SP_HOMUNCULUS]  = M("homunculus",   'i', CLR_GREEN,   2, 12,  6, 1, 3, MF_DOORS,             "bites",   60, 100, 1, 2, GRP_NONE,  0,0, 0,0),
    [SP_ROTHE]       = M("rothe",        'q', CLR_BROWN,   2,  9,  7, 1, 3, 0,                    "bites",  400, 100, 0, 4, GRP_NONE,  1,3, 1,8),
    [SP_DINGO]       = M("dingo",        'd', CLR_YELLOW,  4, 16,  7, 1, 5, 0,                    "bites",  400, 200, 0, 1, GRP_NONE,  0,0, 0,0),
    [SP_SOLDIER_ANT] = M("soldier ant",  'a', CLR_BLUE,    3, 18,  3, 2, 4, 0,                    "bites",   20,   5, 1, 3, GRP_SMALL, 3,4, 0,0),
    [SP_WOLF]        = M("wolf",         'd', CLR_BROWN,   5, 12,  4, 2, 4, 0,                    "bites",  500, 250, 0, 2, GRP_SMALL, 0,0, 0,0),
    [SP_GNOME_KING]  = M("gnome king",   'G', CLR_MAGENTA, 5, 10, 10, 2, 6, MF_DOORS | MF_WEAPON, "hits",   750, 150, 0, 1, GRP_NONE,  0,0, 0,0),
    [SP_CAVE_SPIDER] = M("cave spider",  's', CLR_GREY,    1, 12,  3, 1, 2, 0,                    "bites",   50,  50, 1, 2, GRP_LARGE, 0,0, 0,0),
    /* townsfolk: never generated at random, never hostile (see talk.c) */
    [SP_VILLAGER]    = M("villager",     '@', CLR_GREY,    0, 12, 10, 1, 2, MF_DOORS,             "hits",     0,   0, 0, 0, GRP_NONE,  0,0, 0,0),
};
/* experience for a kill (exper.c: experience, simplified): 1 + level^2, +3/+5 for speed
   over 12/18, +5 for a weapon attack, +level for each extra attack */
int species_xp(int sp) {
    const Species *s = &SPECIES[sp];
    int xp = 1 + s->lvl * s->lvl;
    if (s->speed > 12) xp += s->speed > 18 ? 5 : 3;
    if (s->flags & MF_WEAPON) xp += 5;
    if (s->n2) xp += s->lvl;
    if (s->n3) xp += s->lvl;
    return xp;
}
