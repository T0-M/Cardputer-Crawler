/* core/monst.h - monster species table (our own data, see docs/m2-turn-and-combat.md). */
#ifndef MONST_H
#define MONST_H
#include <stdint.h>
enum { MF_DOORS = 1, MF_ERRATIC = 2, MF_WEAPON = 4 };
typedef struct {
    const char *name; char sym; uint8_t colour;
    int lvl, speed, ac, dmg_n, dmg_d;
    uint8_t flags;
    const char *hitverb;    /* "bites", "hits" */
    int cwt, cnutrit;       /* corpse weight and nutrition (our numbers) */
    uint8_t tiny;           /* very small: leaves a corpse less often */
} Species;
enum { SP_JACKAL, SP_RAT, SP_NEWT, SP_GNOME, SP_BAT, SP_COUNT };
extern const Species SPECIES[SP_COUNT];
int species_xp(int sp);
#endif
