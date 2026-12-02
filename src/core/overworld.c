/* core/overworld.c - the land above the dungeon (dlvl 0): the walled town of Fenwold,
   the moor around it, and the ruin over the old cistern where the dungeon begins.
   Hand-made, like the design asks; always daylight. See docs/m5-overworld.md. */
#include "game_int.h"
#include "monst.h"
#include "rng.h"
#include <stdlib.h>
#include <string.h>

/* " grass  = road  ; brush  T tree  ~ river  W town/ruin wall  H house wall  . house floor
   + door  > the cistern stair */
static const char *const OVERWORLD[MAP_H] = {
"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
"TTT\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"TTT\"\"\"\"\";;\"\"~~\"\"\"\"\"\"TTTT",
"TT\"WWWWWWWWWWWWWWWWWWWW\"\"T\"\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"\"\"TT",
"T\"\"WHHHHHHH====HHHHHHHW\"\"T\"\"\";;\"\"\"\"\"\"~~\"\"\"\"\"\"\"TT",
"T\"\"WH.....H====H.....HW\"\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"TT\"\"\"TT",
"T\"\"WH.....+====+.....HW\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"\"TTT\"\"TT",
"T\"\"WH.....H====H.....HW\"\"\";;\"\"\"\"\"\"\"\"~~\"\"\"\"T\"\"\"\"T",
"T\"\"WHHHHHHH====HHHHHHHW\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"\"\"\"T",
"T\"\"W==================W\"\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"\"\"\";;\"T",
"T\"\"WHHHH==========HHHHW\"\"\"TT\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"\"\"T",
"T\"\"WH..+=\"\"===\"\"==+..HW\"\"TTTT\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"\"T",
"T\"\"WHHHH==========HHHHW\"\"\"TT\"\"\"\"\"\"\"\"\"\"~~\"\"WW\"W\"T",
"T\"\"WWWWWWWWW==WWWWWWWWW\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"W\">W\"T",
"T\"\"\"\"\"\"\"\"\"\"\"==\"\"\"\"\"\"\"\"\"\"\"\";;\"\"\"\"\"\"\"\"\"\"~~\"\"W=\"W\"T",
"T;;\"\"\"\"\"\"\"\"\"================================\"\"\"T",
"T;;;\"\"TT\"\"\"\"==\"\"\"\"\"\"\";;\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"\"T",
"T;;\"\"TTTT\"\"\"==\"\"\"\"\"\"\"\"\"\"\"\"\"\"TT\"\"\"\"\"\"\"~~\"\"\"\";;\"TT",
"TT\"\"\"TTT\"\"\"\"==\"\"\"\"\"\";;\"\"\"\"\"\"TTT\"\"\"\"\"\"~~\"\"\"\"\"\"\"TT",
"TTT\"\"\"\"\"\"\"\"\"==\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"~~\"\"\"\"\"\"TTT",
"TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
};

/* townsfolk: NPC table index (talk.c), where they stand */
static const int TOWNSFOLK[][3] = { { 0, 7, 5 }, { 1, 18, 5 }, { 2, 12, 11 }, { 3, 5, 10 } };

const char *game_place(const Game *g) { return g->dlvl == 0 ? "Fenwold Moor" : NULL; }

void overworld_make(Game *g) {
    memset(g->lit, 1, sizeof g->lit);           /* daylight everywhere */
    memset(g->seen, 1, sizeof g->seen);         /* you grew up here: the whole moor is on your map */
    memset(g->flags, 0, sizeof g->flags);
    for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) g->tile[y][x] = OVERWORLD[y][x];
    /* the town is everything inside the walls; houses are roofed */
    for (int y = 3; y <= 11; y++) for (int x = 4; x <= 21; x++) g->flags[y][x] |= F_TOWN;
    for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) {
        char t = g->tile[y][x];
        if (t == T_FLOOR || (t == T_DOOR_C && (g->flags[y][x] & F_TOWN))) g->flags[y][x] |= F_INDOOR;
    }
    g->n_mon = 0; g->n_floor = 0;
    for (size_t i = 0; i < sizeof TOWNSFOLK / sizeof TOWNSFOLK[0]; i++) {
        Monster *m = &g->mon[g->n_mon++];
        memset(m, 0, sizeof *m);
        m->sp = SP_VILLAGER; m->npc = (uint8_t)(TOWNSFOLK[i][0] + 1);
        m->x = TOWNSFOLK[i][1]; m->y = TOWNSFOLK[i][2];
        m->alive = 1; m->hp = m->hpmax = 20; m->facing = DIR_S; m->movement = NORMAL_SPEED;
    }
    /* a few animals out on the moor, away from the road south of the gate */
    for (int k = 0, tries = 0; k < 4 && tries < 200; tries++) {
        int x = rn2(MAP_W), y = rn2(MAP_H);
        char t = g->tile[y][x];
        if ((t != T_GRASS && t != T_BRUSH) || (g->flags[y][x] & F_TOWN) || mon_at(g, x, y)) continue;
        if (abs(x - 12) + abs(y - 17) < 12) continue;
        spawn_monster(g, x, y, rn2(2));
        k++;
    }
}
