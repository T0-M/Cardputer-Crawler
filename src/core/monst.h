/* core/monst.h - monster species table (our own data, see docs/m2-turn-and-combat.md
   and docs/m4-dungeon.md). */
#ifndef MONST_H
#define MONST_H
#include <stdint.h>
enum { MF_DOORS = 1, MF_ERRATIC = 2, MF_WEAPON = 4 };
enum { GRP_NONE, GRP_SMALL, GRP_LARGE };
typedef struct {
    const char *name; char sym; uint8_t colour;
    int lvl, speed, ac, dmg_n, dmg_d;
    uint8_t flags;
    const char *hitverb;    /* "bites", "hits" */
    int cwt, cnutrit;       /* corpse weight and nutrition (our numbers) */
    uint8_t tiny;           /* very small: leaves a corpse less often */
    uint8_t freq, grp;      /* generation frequency 0..5 (0 = never random), group size */
    int n2, d2, n3, d3;     /* extra attacks (0 = none) */
} Species;
enum { SP_JACKAL, SP_RAT, SP_NEWT, SP_GNOME, SP_BAT,
       SP_FOX, SP_KOBOLD, SP_COYOTE, SP_GIANT_RAT, SP_GECKO, SP_LARGE_KOBOLD, SP_HOBBIT,
       SP_HILL_ORC, SP_GNOME_LORD, SP_GIANT_ANT, SP_DWARF, SP_HOMUNCULUS, SP_ROTHE,
       SP_DINGO, SP_SOLDIER_ANT, SP_WOLF, SP_GNOME_KING, SP_CAVE_SPIDER, SP_VILLAGER, SP_COUNT };
extern const Species SPECIES[SP_COUNT];
int species_xp(int sp);
#endif
