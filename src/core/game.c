/* core/game.c - test level, movement, the speed-based turn loop, monsters and melee.
   Rules follow docs/m2-turn-and-combat.md (NetHack-faithful formulas, clean-room code). */
#include "game_int.h"
#include "monst.h"
#include "rng.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int game_test_map = 0;
const int DIR_DX[4] = { 0, 1, 0, -1 };
const int DIR_DY[4] = { -1, 0, 1, 0 };

static const char *LEVEL[MAP_H] = {
"################################",
"#######.......##################",
"#######.......#########.......##",
"#######...<...+.......'.......##",
"#######.......#########...>...##",
"##########.############.......##",
"##########.####################",
"##########.#####################",
"##########...........+.......###",
"###############.######.......###",
"###############.######.......###",
"###############.######.......###",
"###############.################",
"###########.........############",
"###########.........############",
"###########.........############",
"###############.################",
"###############.################",
"###############.################",
"################################",
};
static const int ROOMS[][4] = { {7,1,13,4}, {23,2,29,5}, {22,8,28,11}, {11,13,19,15} };
/* a small second level so the stairs lead somewhere (real generation is Milestone 4) */
static const char *LEVEL2[MAP_H] = {
"################################",
"##.........#####################",
"##.........#######......########",
"##.........+......'.....########",
"##.........#######..<...########",
"######.###########......########",
"######.#########################",
"######.#########################",
"######.......##############.####",
"############.##############.####",
"#########.........#####.........",
"#########.........+.............",
"#########.........#####.........",
"#########.........#####.........",
"############.###################",
"############.###################",
"############.......#############",
"################################",
"################################",
"################################",
};
static const int ROOMS2[][4] = { {2,1,10,4}, {19,2,24,5}, {9,10,17,13}, {23,10,31,13} };

/* ---------- messages ---------- */
void pline(Game *g, const char *fmt, ...) {
    char buf[MSG_LEN];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    if (g->n_msgs < MAX_MSGS) snprintf(g->msgs[g->n_msgs++], MSG_LEN, "%s", buf);
    if (g->n_hist == HIST_LEN) { memmove(g->hist[0], g->hist[1], sizeof g->hist[0] * (HIST_LEN - 1)); g->n_hist--; }
    snprintf(g->hist[g->n_hist++], MSG_LEN, "%s", buf);
}
#define LINE_CHARS 53   /* the message line in the 6x10 font (a longer one alone drops to 5x8) */
static int msg_page_end(const Game *g) {   /* index after the last message on the current page */
    int len = 0, i = g->msg_cur;
    for (; i < g->n_msgs; i++) {
        int l = (int)strlen(g->msgs[i]);
        int need = len ? len + 2 + l : l;
        int reserve = (i + 1 < g->n_msgs) ? 9 : 0;   /* room for " --More--" */
        if (len && need + reserve > LINE_CHARS) break;
        len = need;
    }
    return i;
}
int game_msg_page(const Game *g, char *out, int outlen) {
    int end = msg_page_end(g);
    out[0] = 0;
    for (int i = g->msg_cur; i < end; i++) {
        if (i > g->msg_cur) strncat(out, "  ", outlen - strlen(out) - 1);
        strncat(out, g->msgs[i], outlen - strlen(out) - 1);
    }
    if (end < g->n_msgs) { strncat(out, " --More--", outlen - strlen(out) - 1); return 1; }
    return 0;
}

/* ---------- world queries ---------- */
char game_tile(const Game *g, int x, int y) {
    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return T_WALL;
    return g->tile[y][x];
}
int game_blocks(char t) { return t == T_WALL || t == T_DOOR_C || t == T_TWALL || t == T_HOUSE; }
int game_solid(char t) { return game_blocks(t) || t == T_TREE || t == T_WATER; }
Monster *mon_at(Game *g, int x, int y) {
    for (int i = 0; i < g->n_mon; i++)
        if (g->mon[i].alive && g->mon[i].x == x && g->mon[i].y == y) return &g->mon[i];
    return NULL;
}
int floor_top(const Game *g, int x, int y) {
    for (int i = g->n_floor - 1; i >= 0; i--)
        if (g->floor[i].x == x && g->floor[i].y == y) return i;
    return -1;
}
int floor_count(const Game *g, int x, int y) {
    int n = 0;
    for (int i = 0; i < g->n_floor; i++) n += g->floor[i].x == x && g->floor[i].y == y;
    return n;
}
void floor_add(Game *g, const Obj *o) {
    if (g->n_floor >= MAX_ITEM) floor_remove(g, 0);      /* the oldest object crumbles away */
    g->floor[g->n_floor++] = *o;
}
void floor_remove(Game *g, int i) {
    memmove(&g->floor[i], &g->floor[i + 1], sizeof(Obj) * (size_t)(g->n_floor - i - 1));
    g->n_floor--;
}
static uint8_t obj_colour(const Game *g, const Obj *o) {
    if (o->type == O_CORPSE) return SPECIES[o->corpsenm].colour;
    if (OBJ[o->type].cls == OC_POTION)
        return o->type == O_POT_WATER ? CLR_GREY : POT_APPEAR_CLR[g->appear[o->type]];
    return OBJ[o->type].colour;
}
int game_thing_at(const Game *g, int x, int y, Thing *t) {
    Monster *m = mon_at((Game *)g, x, y);
    if (m) { *t = (Thing){ SPECIES[m->sp].sym, m->npc ? (uint8_t)npc_colour(m->npc) : SPECIES[m->sp].colour, 1, x, y, m->sp, m->npc, m->facing }; return 1; }
    int i = floor_top(g, x, y);
    if (i >= 0) { *t = (Thing){ obj_glyph(g->floor[i].type), obj_colour(g, &g->floor[i]), 0, x, y, -1, 0, 0 }; return 1; }
    return 0;
}
int game_things(const Game *g, Thing *out, int max) {
    int n = 0;
    for (int i = 0; i < g->n_floor && n < max; i++) {
        const Obj *o = &g->floor[i];
        if (!mon_at((Game *)g, o->x, o->y) && floor_top(g, o->x, o->y) == i)
            out[n++] = (Thing){ obj_glyph(o->type), obj_colour(g, o), 0, o->x, o->y, -1, 0, 0 };
    }
    for (int i = 0; i < g->n_mon && n < max; i++)
        if (g->mon[i].alive)
            out[n++] = (Thing){ SPECIES[g->mon[i].sp].sym, g->mon[i].npc ? (uint8_t)npc_colour(g->mon[i].npc) : SPECIES[g->mon[i].sp].colour,
                                1, g->mon[i].x, g->mon[i].y, g->mon[i].sp, g->mon[i].npc, g->mon[i].facing };
    return n;
}

/* ---------- setup ---------- */
static void add_mon(Game *g, int sp, int x, int y, int asleep) {
    Monster *m = NULL;
    for (int i = 0; i < g->n_mon; i++) if (!g->mon[i].alive) { m = &g->mon[i]; break; }
    if (!m) { if (g->n_mon >= MAX_MON) return; m = &g->mon[g->n_mon++]; }
    memset(m, 0, sizeof *m);
    m->sp = sp; m->x = x; m->y = y; m->alive = 1; m->asleep = (uint8_t)asleep;
    m->facing = rn2(4);
    int lvl = SPECIES[sp].lvl;
    m->hpmax = m->hp = lvl == 0 ? rnd(4) : dice(lvl, 8);     /* NetHack makemon.c: newmonhp */
    m->movement = NORMAL_SPEED;
}

/* makemon.c: rndmonst: species whose level lies between depth/6 and (depth + XL)/2,
   weighted by frequency */
static int outdoor_ok(const Game *g, int sp) {   /* only wild animals on the moor */
    if (g->dlvl != 0) return 1;
    return sp == SP_JACKAL || sp == SP_NEWT || sp == SP_FOX || sp == SP_COYOTE || sp == SP_GECKO ||
           sp == SP_GIANT_RAT || sp == SP_WOLF || sp == SP_DINGO;
}
static int rndmonst(const Game *g) {
    int minl = g->dlvl / 6, maxl = (g->dlvl + g->xl) / 2, tot = 0;
    for (int i = 0; i < SP_COUNT; i++) if (SPECIES[i].lvl >= minl && SPECIES[i].lvl <= maxl && outdoor_ok(g, i)) tot += SPECIES[i].freq;
    if (tot == 0) return g->dlvl == 0 ? SP_JACKAL : SP_NEWT;
    int r = rn2(tot);
    for (int i = 0; i < SP_COUNT; i++) {
        if (SPECIES[i].lvl < minl || SPECIES[i].lvl > maxl || !outdoor_ok(g, i)) continue;
        if (r < SPECIES[i].freq) return i;
        r -= SPECIES[i].freq;
    }
    return SP_NEWT;
}
/* a random monster at (x,y), with its group around it (makemon.c: m_initgrp) */
void spawn_monster(Game *g, int x, int y, int asleep) {
    int sp = rndmonst(g);
    add_mon(g, sp, x, y, asleep);
    int grp = SPECIES[sp].grp;
    if (grp == GRP_NONE || g->dlvl == 0) return;      /* animals on the moor come alone */
    int cnt = rnd(grp == GRP_SMALL ? 3 : 10);
    cnt /= g->xl < 3 ? 4 : g->xl < 5 ? 2 : 1;
    if (!cnt) cnt = 1;
    for (int k = 0; k < cnt; k++) {
        for (int t = 0; t < 12; t++) {
            int nx = x + rn2(5) - 2, ny = y + rn2(5) - 2;
            if (game_solid(game_tile(g, nx, ny)) || mon_at(g, nx, ny) || (nx == g->px && ny == g->py)) continue;
            add_mon(g, sp, nx, ny, asleep);
            break;
        }
    }
}
static void load_map(Game *g, const char *const *rows, const int (*rooms)[4], int nrooms) {
    memset(g->tile, 0, sizeof g->tile); memset(g->lit, 0, sizeof g->lit); memset(g->seen, 0, sizeof g->seen);
    memset(g->flags, 0, sizeof g->flags);
    for (int y = 0; y < MAP_H; y++) {
        size_t n = strlen(rows[y]);
        for (int x = 0; x < MAP_W; x++) g->tile[y][x] = (size_t)x < n ? rows[y][x] : T_WALL;
    }
    for (int r = 0; r < nrooms; r++)
        for (int y = rooms[r][1]; y <= rooms[r][3]; y++)
            for (int x = rooms[r][0]; x <= rooms[r][2]; x++) g->lit[y][x] = 1;
    g->n_mon = 0; g->n_floor = 0;
}
static void put_obj(Game *g, int type, int x, int y) {
    Obj o = type < 0 ? mkobj_random(g) : mkobj_type(g, type);
    o.x = (int16_t)x; o.y = (int16_t)y;
    floor_add(g, &o);
}
static void make_level(Game *g, int lev) {
    if (lev == 0) { overworld_make(g); return; }
    if (!game_test_map) { mklev(g, lev); return; }
    if (lev == 1) {
        load_map(g, LEVEL, ROOMS, 4);
        add_mon(g, SP_JACKAL, 15, 13, 1);
        add_mon(g, SP_JACKAL, 17, 13, 1);
        add_mon(g, SP_RAT, 10, 7, 1);
        add_mon(g, SP_NEWT, 8, 2, 1);
        add_mon(g, SP_GNOME, 26, 10, 1);
        add_mon(g, SP_BAT, 27, 3, 1);
        put_obj(g, O_POT_HEALING + rn2(O_POT_WATER - O_POT_HEALING + 1), 13, 13);
        put_obj(g, O_DAGGER, 18, 15);
        put_obj(g, O_GOLD, 24, 9);
        put_obj(g, O_SCR_FIRST + rn2(O_SCR_LAST - O_SCR_FIRST + 1), 9, 2);
        put_obj(g, O_APPLE, 12, 14);
        put_obj(g, O_SMALL_SHIELD, 28, 4);
        put_obj(g, -1, 8, 4);
        put_obj(g, -1, 27, 11);
        put_obj(g, -1, 16, 15);
    } else {
        load_map(g, LEVEL2, ROOMS2, 4);
        add_mon(g, SP_JACKAL, 5, 2, 1);
        add_mon(g, SP_JACKAL, 6, 3, 1);
        add_mon(g, SP_JACKAL, 8, 1, 0);
        add_mon(g, SP_GNOME, 12, 12, 1);
        add_mon(g, SP_GNOME, 27, 11, 1);
        add_mon(g, SP_RAT, 13, 16, 1);
        add_mon(g, SP_BAT, 30, 12, 1);
        add_mon(g, SP_NEWT, 15, 11, 1);
        for (int k = 0; k < 7; k++) {
            static const int P[7][2] = { {3,2}, {9,4}, {10,11}, {16,13}, {25,13}, {30,10}, {17,16} };
            put_obj(g, -1, P[k][0], P[k][1]);
        }
        put_obj(g, O_GOLD, 4, 4);
        put_obj(g, O_FOOD_RATION, 24, 12);
    }
}

void game_init(Game *g, uint64_t seed) {
    memset(g, 0, sizeof *g);
    g->seed = seed; rng_seed(seed);
    g->facing = DIR_N; g->movement = NORMAL_SPEED;
    g->hp = g->hpmax = 16; g->pw = g->pwmax = 5; g->xl = 1; g->gold = 12; g->dlvl = 1;
    g->st = 16; g->dx = 14; g->con = 14; g->uhunger = 900; g->uhs = UHS_NOT_HUNGRY;
    items_init(g);                 /* appearances and the starting kit */
    if (game_test_map) {
        make_level(g, 1);
        g->px = 15; g->py = 17;
        pline(g, "You stand in a damp passage. The air smells of old stone.");
    } else {                       /* the road south of Fenwold */
        g->dlvl = 0;
        make_level(g, 0);
        g->px = 12; g->py = 17;
        pline(g, "Ahead lies the walled town of Fenwold.");
    }
    game_update_vision(g);
}

void game_new(Game *g) {
    uint64_t seed = g->seed * 6364136223846793005ull + (uint64_t)g->turn * 1442695040888963407ull + 1;
    int mm = g->show_minimap;
    game_init(g, seed);
    g->show_minimap = mm;
}

/* stairs: keep the level you leave, then load or make the one you go to */
static void change_level_at(Game *g, int to, int ax, int ay) {
    LevelSave *s = &g->saved[g->dlvl];
    memcpy(s->tile, g->tile, sizeof g->tile); memcpy(s->lit, g->lit, sizeof g->lit);
    memcpy(s->seen, g->seen, sizeof g->seen); memcpy(s->flags, g->flags, sizeof g->flags);
    memcpy(s->mon, g->mon, sizeof g->mon); s->n_mon = g->n_mon;
    memcpy(s->floor, g->floor, sizeof g->floor); s->n_floor = g->n_floor; s->made = 1;
    s = &g->saved[to];
    if (s->made) {
        memcpy(g->tile, s->tile, sizeof g->tile); memcpy(g->lit, s->lit, sizeof g->lit);
        memcpy(g->seen, s->seen, sizeof g->seen); memcpy(g->flags, s->flags, sizeof g->flags);
        memcpy(g->mon, s->mon, sizeof g->mon); g->n_mon = s->n_mon;
        memcpy(g->floor, s->floor, sizeof g->floor); g->n_floor = s->n_floor;
    } else make_level(g, to);
    char want = to > g->dlvl ? T_UP : T_DOWN;
    g->dlvl = to;
    if (ax >= 0) { g->px = ax; g->py = ay; }
    else for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++)
        if (g->tile[y][x] == want) { g->px = x; g->py = y; }
    Monster *m = mon_at(g, g->px, g->py);     /* someone on the stairs steps aside */
    if (m) for (int d = 0; d < 4; d++) {
        int nx = g->px + DIR_DX[d], ny = g->py + DIR_DY[d];
        if (!game_solid(game_tile(g, nx, ny)) && !mon_at(g, nx, ny)) { m->x = nx; m->y = ny; break; }
    }
}
static void change_level(Game *g, int to) { change_level_at(g, to, -1, -1); }

/* scroll of return: home to Fenwold, leaving a gate on this square that the town gate leads back to */
void read_return(Game *g) {
    if (g->dlvl == 0) { pline(g, "The letters flare and fade. You are already above ground."); return; }
    if (g->gate_lvl) {                            /* only one gate at a time: the old one closes */
        if (g->gate_lvl == g->dlvl) g->tile[g->gate_y][g->gate_x] = g->gate_under;
        else g->saved[g->gate_lvl].tile[g->gate_y][g->gate_x] = g->gate_under;
    }
    g->gate_lvl = g->dlvl; g->gate_x = g->px; g->gate_y = g->py;
    g->gate_under = g->tile[g->py][g->px];
    g->tile[g->py][g->px] = T_GATE;
    change_level_at(g, 0, TOWN_GATE_X - 1, TOWN_GATE_Y);
    g->tile[TOWN_GATE_Y][TOWN_GATE_X] = T_GATE;
    g->facing = DIR_E;
    pline(g, "The world folds. You stand in Fenwold, beside a shimmering gate.");
}
/* stepping into a gate: down from town (and it closes), or home from the dungeon side */
int use_gate(Game *g) {
    if (g->dlvl == 0) {
        if (!g->gate_lvl) return 0;
        g->tile[TOWN_GATE_Y][TOWN_GATE_X] = T_ROAD;
        int lv = g->gate_lvl; g->gate_lvl = 0;
        change_level_at(g, lv, g->gate_x, g->gate_y);
        g->tile[g->py][g->px] = g->gate_under;
        pline(g, "You step through the gate. It closes behind you.");
        return 1;
    }
    change_level_at(g, 0, TOWN_GATE_X - 1, TOWN_GATE_Y);
    g->facing = DIR_E;
    pline(g, "You step through the gate and come out in Fenwold.");
    return 1;
}
static int use_stairs(Game *g, int down) {
    char t = game_tile(g, g->px, g->py);
    if (down && t != T_DOWN) { pline(g, "There are no stairs down here."); return 0; }
    if (!down && t != T_UP) { pline(g, "There are no stairs up here."); return 0; }
    if (encumbrance(g) >= 3) { pline(g, "You can't climb the stairs with this load."); return 0; }
    if (!down && g->dlvl == 1 && game_test_map) { pline(g, "These stairs lead out of the dungeon. Not yet."); return 0; }
    if (down && g->dlvl >= (game_test_map ? 2 : MAX_LEV)) { pline(g, "Rubble blocks the stairs further down."); return 0; }
    change_level(g, g->dlvl + (down ? 1 : -1));
    if (g->dlvl == 0) pline(g, "You climb out into daylight, among the ruins over the old cistern.");
    else if (g->dlvl == 1 && down) pline(g, "You go down the worn steps into the old cistern.");
    else pline(g, down ? "You go down the stairs." : "You climb up the stairs.");
    return 1;
}

/* ---------- formulas (see design note) ---------- */
int mcalcmove(int speed) {            /* NetHack mon.c: mcalcmove, random rounding to 12s */
    int adj = speed % NORMAL_SPEED;
    speed -= adj;
    if (rn2(NORMAL_SPEED) < adj) speed += NORMAL_SPEED;
    return speed;
}
static int abon(const Game *g) {      /* weapon.c: abon (St and Dx, +1 below level 3) */
    int st = acurr_st(g);
    int s = st < 6 ? -2 : st < 8 ? -1 : st < 17 ? 0 : 1;
    if (g->xl < 3) s += 1;
    if (g->dx < 4) return s - 3;
    if (g->dx < 6) return s - 2;
    if (g->dx < 8) return s - 1;
    if (g->dx < 14) return s;
    return s + g->dx - 14;
}
static int dbon(const Game *g) { int st = acurr_st(g); return st < 6 ? -1 : st < 16 ? 0 : st < 18 ? 1 : 2; }
int acurr_st(const Game *g) { return g->st - (g->uhs >= UHS_WEAK); }   /* Weak costs 1 St */
long newuexp(int lev) {               /* exper.c: newuexp */
    if (lev < 1) return 0;
    if (lev < 10) return 10L * (1L << lev);
    if (lev < 20) return 10000L * (1L << (lev - 10));
    return 10000000L * (long)(lev - 19);
}
/* where does the attacker stand relative to the defender's facing? 0 front, 2 side, 4 behind */
static int flank_bonus(int def_facing, int dx, int dy) {
    for (int d = 0; d < 4; d++)
        if (DIR_DX[d] == dx && DIR_DY[d] == dy) {
            int rel = (d - def_facing + 4) & 3;
            return rel == 0 ? 0 : rel == 2 ? 4 : 2;
        }
    return 0;
}
int hero_to_hit(const Game *g, const Monster *m) {
    /* uhitm.c: find_roll_to_hit: 1 + Luck + abon + AC + uhitinc + level (+ weapon to-hit) */
    int tmp = 1 + 0 + abon(g) + SPECIES[m->sp].ac + 0 + g->xl + wep_hitbon(g);
    if (m->flee) tmp += 2;
    if (m->asleep) tmp += 2;
    tmp += flank_bonus(m->facing, g->px - m->x, g->py - m->y);
    return tmp;
}
int mon_to_hit(const Game *g, const Monster *m) {
    /* mhitu.c: mattacku: AC_VALUE(u.uac) + 10 + monster level */
    int acv = g->ac >= 0 ? g->ac : -rnd(-g->ac);
    int tmp = acv + 10 + SPECIES[m->sp].lvl;
    tmp += flank_bonus(g->facing, m->x - g->px, m->y - g->py);
    return tmp <= 0 ? 1 : tmp;
}

/* ---------- vision ---------- */
int clear_line(const Game *g, int x0, int y0, int x1, int y1) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        if (x0 == x1 && y0 == y1) return 1;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
        if ((x0 != x1 || y0 != y1) && game_blocks(game_tile(g, x0, y0))) return 0;
    }
}
void game_update_vision(Game *g) {
    for (int d = 0; d < 4; d++) {
        int x = g->px + DIR_DX[d], y = g->py + DIR_DY[d];
        if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H) g->seen[y][x] = 1;
    }
    g->seen[g->py][g->px] = 1;
    double fx = DIR_DX[g->facing], fy = DIR_DY[g->facing], rx = -fy, ry = fx;
    for (int i = -40; i <= 40; i++) {
        double k = i / 40.0 * 1.3, dx = fx + rx * k, dy = fy + ry * k, len = sqrt(dx * dx + dy * dy);
        dx /= len; dy /= len;
        for (double s = 0; s < 14.0; s += 0.1) {
            int cx = (int)floor(g->px + 0.5 + dx * s), cy = (int)floor(g->py + 0.5 + dy * s);
            if (cx < 0 || cy < 0 || cx >= MAP_W || cy >= MAP_H) break;
            if (game_blocks(g->tile[cy][cx])) { g->seen[cy][cx] = 1; break; }
            if (!g->lit[cy][cx] && s > 2.6) break;
            g->seen[cy][cx] = 1;
        }
    }
}

/* ---------- hero actions ---------- */
static void hero_gain_xp(Game *g, int xp) {
    g->exp += xp;
    while (g->xl < 30 && g->exp >= newuexp(g->xl)) {
        g->xl++;
        int inc = rnd(8);
        g->hpmax += inc; g->hp += inc;
        pline(g, "Welcome to experience level %d.", g->xl);
    }
}
static int rnl20(void) { return rn2(20); }   /* rnl() with Luck 0 */
static void kill_mon(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    m->alive = 0;
    g->fx_killed = (int)(m - g->mon) + 1;
    pline(g, "You kill the %s!", s->name);
    corpse_drop(g, m->sp, m->x, m->y);
    hero_gain_xp(g, species_xp(m->sp));
}
static void hero_attack(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    int tmp = hero_to_hit(g, m);
    m->asleep = 0;
    if (tmp > rnd(20)) {
        int dmg = wep_damage(g) + dbon(g);
        if (dmg < 1) dmg = 1;
        m->hp -= dmg;
        g->fx_hit = 1; g->fx_hx = m->x; g->fx_hy = m->y;
        if (m->hp <= 0) kill_mon(g, m);
        else pline(g, "You hit the %s!", s->name);
    } else pline(g, "You miss the %s.", s->name);
}
/* returns 1 if the action took time */
static int try_step(Game *g, int dir) {
    int stumble = 0;
    if (g->confused && !rn2(5)) { dir = rn2(4); stumble = 1; }   /* hack.c: confdir */
    int nx = g->px + DIR_DX[dir], ny = g->py + DIR_DY[dir];
    char t = game_tile(g, nx, ny);
    Monster *m = mon_at(g, nx, ny);
    if (m && m->npc) {                         /* walking into townsfolk starts a conversation */
        if (dir == g->facing && !stumble) { talk_start(g, m); return 0; }
        pline(g, "%s is in your way.", npc_label(m->npc));
        return stumble;
    }
    if (m) {
        if (dir == g->facing || stumble) { hero_attack(g, m); return 1; }
        pline(g, "You must face the %s to fight it.", SPECIES[m->sp].name);
        return 0;
    }
    if (t == T_WALL || t == T_TWALL || t == T_HOUSE) { pline(g, "You bump into the wall."); return stumble; }
    if (t == T_DOOR_C) { pline(g, "The door is closed."); return 0; }
    if (t == T_TREE) { pline(g, "The trees grow too thick to pass."); return stumble; }
    if (t == T_WATER) { pline(g, "The river runs deep and cold here. You'd rather not swim."); return stumble; }
    if (encumbrance(g) >= 5) { pline(g, "You are carrying too much to move."); return 0; }
    if (t == T_BRUSH && game_tile(g, g->px, g->py) != T_BRUSH) pline(g, "You push into the brush. It's slow going.");
    g->brush = t == T_BRUSH;                   /* travel: brush takes two turns a step */
    g->px = nx; g->py = ny;
    int n = floor_count(g, nx, ny), top = floor_top(g, nx, ny);
    if (n == 1) { char nm[MSG_LEN]; obj_name(g, &g->floor[top], nm, sizeof nm); pline(g, "You see here %s.", nm); }
    else if (n > 1) pline(g, "There are several objects here.");
    if (t == T_DOWN) pline(g, "There is a staircase down here.");
    else if (t == T_UP) pline(g, "There is a staircase up here.");
    else if (t == T_GATE) use_gate(g);
    return 1;
}
static int door_ahead(Game *g, int open) {
    int x = g->px + DIR_DX[g->facing], y = g->py + DIR_DY[g->facing];
    char t = game_tile(g, x, y);
    if (open) {
        if (t == T_DOOR_C && (g->flags[y][x] & F_LOCKED)) { pline(g, "This door is locked."); return 0; }
        if (t == T_DOOR_C) {                     /* lock.c: doopen: stuck doors need a few tries */
            if (rnl20() < (acurr_st(g) + g->dx + g->con) / 3) { g->tile[y][x] = T_DOOR_O; pline(g, "The door opens."); }
            else pline(g, "The door is stuck.");
            return 1;
        }
        if (g->flags[y][x] & (F_NODOOR | F_BROKEN)) { pline(g, "This doorway has no door."); return 0; }
        pline(g, t == T_DOOR_O ? "This door is already open." : "You see no door there.");
        return 0;
    }
    if (t == T_DOOR_O) {
        Thing th;
        if (game_thing_at(g, x, y, &th)) { pline(g, "Something's in the way."); return 0; }
        g->tile[y][x] = T_DOOR_C; pline(g, "The door closes."); return 1;
    }
    if (g->flags[y][x] & (F_NODOOR | F_BROKEN)) { pline(g, "This doorway has no door to close."); return 0; }
    pline(g, t == T_DOOR_C ? "This door is already closed." : "You see no door there.");
    return 0;
}
/* dokick.c: kicking a closed door breaks it if rnl(35) < average of St, Dx, Con */
static int kick(Game *g) {
    int x = g->px + DIR_DX[g->facing], y = g->py + DIR_DY[g->facing];
    Monster *m = mon_at(g, x, y);
    int avg = (acurr_st(g) + g->dx + g->con) / 3;
    if (m && m->npc) { pline(g, "You think better of kicking %s.", npc_label(m->npc)); return 0; }
    if (m) {
        m->asleep = 0;
        if (hero_to_hit(g, m) > rnd(20)) {
            int dmg = rnd(avg / 5 > 0 ? avg / 5 : 1);
            m->hp -= dmg;
            g->fx_hit = 1; g->fx_hx = m->x; g->fx_hy = m->y;
            pline(g, "You kick the %s.", SPECIES[m->sp].name);
            if (m->hp <= 0) kill_mon(g, m);
        } else pline(g, "Your clumsy kick misses the %s.", SPECIES[m->sp].name);
        return 1;
    }
    char t = game_tile(g, x, y);
    if (t == T_DOOR_C) {
        if (rn2(35) < avg) {
            g->tile[y][x] = T_FLOOR; g->flags[y][x] = F_BROKEN;
            pline(g, "WHAMM! The door bursts open in splinters.");
        } else pline(g, "WHAMM!");
        return 1;
    }
    if (t == T_WALL || t == T_TWALL || t == T_HOUSE || t == T_TREE) {
        pline(g, "Ouch! That hurts!");
        g->hp -= rnd(g->con > 15 ? 3 : 5);
        if (g->hp <= 0) hero_die(g, "kicked a wall");
        return 1;
    }
    pline(g, "You kick at empty space.");
    return 1;
}
/* ---------- throwing (dothrow.c: throwit, thitmonst; potion.c: potionhit, potionbreathe) ---------- */
static const char *thrown_noun(const Obj *o) {
    int c = OBJ[o->type].cls;
    if (c == OC_POTION) return "flask";
    if (c == OC_SCROLL) return "scroll";
    return OBJ[o->type].name;
}
/* vapours from a flask breaking next to you (or on you) */
static void potion_vapours(Game *g, int type) {
    switch (type) {
    case O_POT_HEALING: case O_POT_EXTRA_HEALING:
        pline(g, "You breathe in the vapours. You feel a little better.");
        if (g->hp < g->hpmax) g->hp++;
        break;
    case O_POT_SLEEPING:
        pline(g, "You breathe in the vapours. You feel rather tired.");
        g->helpless += rnd(5);
        break;
    case O_POT_CONFUSION: case O_POT_BOOZE:
        pline(g, "You breathe in the vapours. You feel somewhat dizzy.");
        g->confused += rnd(5);
        break;
    case O_POT_SICKNESS:
        pline(g, "A foul smell drifts past you.");
        break;
    }
}
static void potion_breaks(Game *g, const Obj *o, int x, int y) {
    if (abs(x - g->px) <= 1 && abs(y - g->py) <= 1) potion_vapours(g, o->type);
}
/* a flask that hit m: 1 damage now and then, then whatever was in it */
static void potion_hits(Game *g, const Obj *o, Monster *m) {
    const char *nm = SPECIES[m->sp].name;
    pline(g, "The flask crashes on the %s and breaks into shards.", nm);
    m->asleep = 0; m->track = 1;
    if (rn2(5) && m->hp > 1) m->hp--;
    int known = 1;
    switch (o->type) {
    case O_POT_HEALING: case O_POT_EXTRA_HEALING:
        m->hp = m->hpmax; pline(g, "The %s looks sound and hale.", nm); break;
    case O_POT_SLEEPING:
        m->asleep = 1; m->sleep_t = (uint8_t)rn1(10, 3); pline(g, "The %s falls asleep.", nm); break;
    case O_POT_CONFUSION: case O_POT_BOOZE:
        m->conf = (uint8_t)rn1(8, 6); pline(g, "The %s looks rather confused.", nm);
        known = o->type == O_POT_CONFUSION; break;
    case O_POT_SICKNESS:
        m->hp = (m->hp + 1) / 2; pline(g, "The %s looks rather ill.", nm); break;
    case O_POT_WATER:
        pline(g, "The %s is soaked.", nm); known = 0; break;
    default:
        pline(g, "The %s looks wet, and no different.", nm); known = 0; break;
    }
    if (known) g->oknown[o->type] = 1;
    potion_breaks(g, o, m->x, m->y);
}
static int throw_to_hit(const Game *g, const Obj *o, const Monster *m, int dist) {
    int tmp = 1 + abon(g) + SPECIES[m->sp].ac + g->xl;
    int d = 3 - dist; tmp += d < -4 ? -4 : d;            /* nearer is easier */
    if (m->asleep) tmp += 2;
    if (m->flee) tmp += 2;
    if (OBJ[o->type].cls == OC_WEAPON) {
        tmp += OBJ[o->type].b + o->spe;
        if (o->type == O_DAGGER) tmp += 2;               /* made for throwing */
        else if (o->type != O_SPEAR) tmp -= 2;           /* swords and axes tumble */
    } else if (OBJ[o->type].cls != OC_POTION) tmp -= 2;
    return tmp;
}
/* where a thrown thing comes down: on the floor, or lost in the river */
static void land(Game *g, Obj o, int x, int y) {
    if (game_tile(g, x, y) == T_WATER) { pline(g, "The %s splashes into the river and is gone.", thrown_noun(&o)); return; }
    if (g->n_floor >= MAX_ITEM) return;
    o.x = (int16_t)x; o.y = (int16_t)y;
    floor_add(g, &o);
}
static void fly_to(Game *g, int x, int y, int end) {   /* for the renderer */
    g->fx_tx = x; g->fx_ty = y; g->fx_fend = end;
    g->fx_fly = abs(x - g->px) + abs(y - g->py) + (end == 2);
}
void throw_obj(Game *g, Obj o, int range) {
    int dx = DIR_DX[g->facing], dy = DIR_DY[g->facing], x = g->px, y = g->py;
    int pot = OBJ[o.type].cls == OC_POTION;
    g->fx_fdir = g->facing;
    if (g->confused && !rn2(3)) {                        /* it slips and goes the wrong way */
        int d = rn2(4); dx = DIR_DX[d]; dy = DIR_DY[d]; g->fx_fdir = d;
        pline(g, "Your hand slips.");
    }
    g->fx_fclr = obj_colour(g, &o); g->fx_fpot = pot; g->fx_fwep = OBJ[o.type].cls == OC_WEAPON;
    fly_to(g, x, y, 0);
    for (int i = 1; i <= range; i++) {
        int nx = x + dx, ny = y + dy;
        char t = game_tile(g, nx, ny);
        if (nx < 0 || ny < 0 || nx >= MAP_W || ny >= MAP_H || game_blocks(t) || t == T_TREE) {
            fly_to(g, x, y, 2);
            if (pot) {
                pline(g, t == T_TREE ? "The flask smashes against a tree." : "The flask smashes against the %s.",
                      t == T_DOOR_C ? "door" : "wall");
                potion_breaks(g, &o, x, y);
                return;
            }
            if (i > 1 || t != T_TREE) pline(g, "The %s hits the %s.", thrown_noun(&o),
                                             t == T_TREE ? "tree" : t == T_DOOR_C ? "door" : "wall");
            break;
        }
        x = nx; y = ny;
        Monster *m = mon_at(g, x, y);
        if (!m) continue;
        if (m->npc) { pline(g, "%s ducks.", npc_label(m->npc)); continue; }
        if (throw_to_hit(g, &o, m, i) > rnd(20)) {
            fly_to(g, x, y, 1);
            if (pot) {
                potion_hits(g, &o, m);
                if (m->hp <= 0) kill_mon(g, m);
                return;
            }
            int dmg = OBJ[o.type].cls == OC_WEAPON ? rnd(OBJ[o.type].a) + o.spe + dbon(g) : rnd(2);
            if (dmg < 1) dmg = 1;
            g->fx_hit = 1; g->fx_hx = x; g->fx_hy = y;
            m->asleep = 0; m->track = 1;
            m->hp -= dmg;
            if (m->hp <= 0) kill_mon(g, m);
            else pline(g, "The %s hits the %s.", thrown_noun(&o), SPECIES[m->sp].name);
            land(g, o, x, y);
            return;
        }
        m->asleep = 0; m->track = 1;
        pline(g, "The %s misses the %s.", thrown_noun(&o), SPECIES[m->sp].name);
    }
    if (g->fx_fend == 0) fly_to(g, x, y, 0);
    if (pot) {                                           /* glass never survives the landing */
        pline(g, game_tile(g, x, y) == T_WATER ? "The flask splashes into the river." : "The flask shatters.");
        potion_breaks(g, &o, x, y);
        return;
    }
    land(g, o, x, y);
}
/* detect.c: dosearch0: each hidden door or passage next to you is found 1 time in 7 */
static int search(Game *g) {
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        int x = g->px + dx, y = g->py + dy;
        if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) continue;
        uint8_t f = g->flags[y][x];
        if (!(f & (F_SDOOR | F_SCORR)) || rn2(7)) continue;
        if (f & F_SDOOR) { g->tile[y][x] = T_DOOR_C; g->flags[y][x] = f & F_LOCKED; pline(g, "You find a hidden door."); }
        else { g->tile[y][x] = T_FLOOR; g->flags[y][x] = 0; pline(g, "You find a hidden passage."); }
        g->seen[y][x] = 1;
    }
    return 1;
}
static void look(Game *g) {
    int x = g->px + DIR_DX[g->facing], y = g->py + DIR_DY[g->facing];
    Monster *m = mon_at(g, x, y);
    int it = floor_top(g, x, y);
    char t = game_tile(g, x, y);
    if (m && m->npc) pline(g, "@  %s.", npc_label(m->npc));
    else if (m) pline(g, "%c  a %s%s.", SPECIES[m->sp].sym, m->asleep ? "sleeping " : "", SPECIES[m->sp].name);
    else if (it >= 0) {
        char nm[MSG_LEN]; obj_name(g, &g->floor[it], nm, sizeof nm);
        pline(g, "%c  %s%s.", obj_glyph(g->floor[it].type), nm, floor_count(g, x, y) > 1 ? " and more" : "");
    }
    else if (t == T_WALL) pline(g, "#  a stone wall.");
    else if (t == T_TWALL) pline(g, "#  a high wall of grey stone.");
    else if (t == T_HOUSE) pline(g, "#  the timbered wall of a house.");
    else if (t == T_TREE) pline(g, "T  a stand of trees.");
    else if (t == T_WATER) pline(g, "~  the river.");
    else if (t == T_BRUSH) pline(g, ";  thick brush.");
    else if (t == T_ROAD) pline(g, "=  the road.");
    else if (t == T_GRASS) pline(g, "\"  open moorland.");
    else if (t == T_DOWN && g->dlvl == 0) pline(g, ">  worn steps going down into the old cistern.");
    else if (t == T_GATE && g->dlvl == 0) pline(g, "O  a shimmering gate, back to dungeon level %d.", g->gate_lvl);
    else if (t == T_GATE) pline(g, "O  a shimmering gate, home to Fenwold.");
    else if (t == T_DOOR_C) pline(g, "+  a closed door.");
    else if (t == T_DOOR_O) pline(g, "'  an open door.");
    else if (t == T_DOWN) pline(g, ">  a staircase down.");
    else if (t == T_UP) pline(g, "<  a staircase up.");
    else pline(g, ".  the floor.");
}

/* ---------- monsters ---------- */
static int dist_map[MAP_H][MAP_W];
static void build_dist(const Game *g, int doors) {
    static int qx[MAP_W * MAP_H], qy[MAP_W * MAP_H];
    for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) dist_map[y][x] = 9999;
    int h = 0, t = 0;
    dist_map[g->py][g->px] = 0; qx[t] = g->px; qy[t++] = g->py;
    while (h < t) {
        int x = qx[h], y = qy[h++];
        for (int d = 0; d < 4; d++) {
            int nx = x + DIR_DX[d], ny = y + DIR_DY[d];
            char c = game_tile(g, nx, ny);
            if ((game_solid(c) && c != T_DOOR_C) || (c == T_DOOR_C && (!doors || (g->flags[ny][nx] & F_LOCKED)))) continue;
            if (dist_map[ny][nx] <= dist_map[y][x] + 1) continue;
            dist_map[ny][nx] = dist_map[y][x] + 1;
            qx[t] = nx; qy[t++] = ny;
        }
    }
}
static int can_see_spot(const Game *g, int x, int y) {
    int d = abs(x - g->px) + abs(y - g->py);
    return d <= 8 && clear_line(g, g->px, g->py, x, y);
}
static int can_see_hero(const Game *g, const Monster *m) {
    int d = abs(m->x - g->px) + abs(m->y - g->py);
    if (d <= 1) return 1;
    if (d > 8) return 0;
    return clear_line(g, m->x, m->y, g->px, g->py);
}
void hero_die(Game *g, const char *killer) {
    if (g->state != STATE_PLAY) return;
    g->state = STATE_DEAD;
    snprintf(g->killer, sizeof g->killer, "%s", killer);
    g->ui_mode = UI_NONE; g->helpless = 0;
    pline(g, "You die...");
}
static void mon_attack1(Game *g, Monster *m, int n, int d, int i);
static void mon_attack(Game *g, Monster *m) {     /* mhitu.c: mattacku, one roll per attack */
    const Species *s = &SPECIES[m->sp];
    mon_attack1(g, m, s->dmg_n, s->dmg_d, 0);
    if (s->n2 && g->state == STATE_PLAY) mon_attack1(g, m, s->n2, s->d2, 1);
    if (s->n3 && g->state == STATE_PLAY) mon_attack1(g, m, s->n3, s->d3, 2);
}
static void mon_attack1(Game *g, Monster *m, int n, int d, int i) {
    const Species *s = &SPECIES[m->sp];
    int behind = flank_bonus(g->facing, m->x - g->px, m->y - g->py) == 4;
    if (mon_to_hit(g, m) > rnd(20 + i)) {
        int dmg = dice(n, d);
        if (g->ac < 0) { dmg -= rnd(-g->ac); if (dmg < 1) dmg = 1; }
        g->hp -= dmg;
        g->fx_hurt++;
        pline(g, behind ? "The %s %s you from behind!" : "The %s %s!", s->name, s->hitverb);
        if (g->hp <= 0 && g->state == STATE_PLAY) {
            char k[48]; snprintf(k, sizeof k, "killed by a %s", s->name);
            hero_die(g, k);
        }
    } else pline(g, "The %s misses.", s->name);
}
static void npc_act(Game *g, Monster *m) {   /* Old Wenna potters about at home; the rest keep their posts */
    int dxh = g->px - m->x, dyh = g->py - m->y;
    if (m->npc != 4 || abs(dxh) + abs(dyh) <= 1 || rn2(4)) return;
    int d = rn2(4), nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
    char t = game_tile(g, nx, ny);
    if (game_solid(t) || t == T_DOOR_O || mon_at(g, nx, ny) || (nx == g->px && ny == g->py)) return;
    if ((g->flags[ny][nx] & (F_TOWN | F_INDOOR)) != (g->flags[m->y][m->x] & (F_TOWN | F_INDOOR))) return;
    m->facing = d; m->x = nx; m->y = ny;
}
static void mon_act(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    if (m->npc) { npc_act(g, m); return; }
    if (m->sleep_t) { m->asleep = 1; m->sleep_t--; return; }   /* drugged: sleeps it off */
    if (m->asleep) {
        if (can_see_hero(g, m) && rn2(3)) m->asleep = 0; else return;
    }
    if (can_see_hero(g, m)) m->track = 1;
    if (m->conf) {                              /* confused: a step any which way, no fighting */
        if (!--m->conf && can_see_spot(g, m->x, m->y)) pline(g, "The %s seems steadier.", s->name);
        int d = rn2(4), nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
        if (!game_solid(game_tile(g, nx, ny)) && !mon_at(g, nx, ny) && !(nx == g->px && ny == g->py)) {
            m->facing = d; m->x = nx; m->y = ny;
        }
        return;
    }
    int dxh = g->px - m->x, dyh = g->py - m->y;
    if (!m->flee && abs(dxh) + abs(dyh) == 1) {
        for (int d = 0; d < 4; d++) if (DIR_DX[d] == dxh && DIR_DY[d] == dyh) m->facing = d;
        mon_attack(g, m);
        return;
    }
    if (!m->flee && m->hp * 3 <= m->hpmax && !rn2(3)) m->flee = (uint8_t)rnd(10);
    build_dist(g, s->flags & MF_DOORS);
    int best = -1, bestv = m->flee ? -1 : dist_map[m->y][m->x];
    if (!m->track && !m->flee) {                /* hasn't noticed you: wander */
        if (rn2(3)) return;
        int d = rn2(4), nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
        if (!game_solid(game_tile(g, nx, ny)) && !mon_at(g, nx, ny) && !(nx == g->px && ny == g->py)) best = d;
    } else if ((s->flags & MF_ERRATIC) && !rn2(3)) {
        int d = rn2(4), nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
        if (!game_solid(game_tile(g, nx, ny)) && !mon_at(g, nx, ny) && !(nx == g->px && ny == g->py)) best = d;
    } else {
        int start = rn2(4);
        for (int k = 0; k < 4; k++) {
            int d = (start + k) & 3, nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
            char c = game_tile(g, nx, ny);
            if ((game_solid(c) && c != T_DOOR_C) || (c == T_DOOR_C && (!(s->flags & MF_DOORS) || (g->flags[ny][nx] & F_LOCKED)))) continue;
            if (mon_at(g, nx, ny) || (nx == g->px && ny == g->py)) continue;
            int v = dist_map[ny][nx];
            if (v >= 9999) continue;
            if (m->flee ? v > bestv : v < bestv) { bestv = v; best = d; }
        }
    }
    if (m->flee) m->flee--;
    if (best < 0) return;
    int nx = m->x + DIR_DX[best], ny = m->y + DIR_DY[best];
    m->facing = best;
    if (game_tile(g, nx, ny) == T_DOOR_C) {     /* humanoids open doors, which takes the move */
        g->tile[ny][nx] = T_DOOR_O;
        if (g->seen[ny][nx]) pline(g, "You see a door open.");
        return;
    }
    m->x = nx; m->y = ny;
}
/* one pass: every monster with enough movement acts once; returns 1 if any can act again */
static int movemon(Game *g) {
    int again = 0;
    for (int i = 0; i < g->n_mon && g->state == STATE_PLAY; i++) {
        Monster *m = &g->mon[i];
        if (!m->alive || m->movement < NORMAL_SPEED) continue;
        m->movement -= NORMAL_SPEED;
        mon_act(g, m);
        if (m->alive && m->movement >= NORMAL_SPEED) again = 1;
    }
    return again;
}
static void regen_hp(Game *g) {   /* allmain.c: regen_hp, level <= 9 branch */
    if (g->hp >= g->hpmax) return;
    if (g->xl <= 9) { if (g->turn % ((30 + 12) / (g->xl + 2) + 1) == 0) g->hp++; }
    else if (g->turn % 3 == 0) g->hp++;
}
/* the hero has spent NORMAL_SPEED; run the world until it is the hero's turn again */
void turn_effects(Game *g);           /* items.c: hunger, sickness, timers, rot */
/* where a wild animal may appear on the moor: open ground well away from the town walls
   (6 squares) and the road (3 squares), so the way to the cistern stays fairly quiet */
int moor_wild_ok(const Game *g, int x, int y) {
    char t = game_tile(g, x, y);
    if ((t != T_GRASS && t != T_BRUSH) || (g->flags[y][x] & F_TOWN)) return 0;
    int dx = x < 3 ? 3 - x : x > 22 ? x - 22 : 0, dy = y < 2 ? 2 - y : y > 12 ? y - 12 : 0;
    if ((dx > dy ? dx : dy) < 6) return 0;
    for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) if (game_tile(g, x + i, y + j) == T_ROAD) return 0;
    return 1;
}
int moor_wild_count(const Game *g) {
    int n = 0;
    for (int i = 0; i < g->n_mon; i++) n += g->mon[i].alive && !g->mon[i].npc;
    return n;
}
static void spawn_far(Game *g) {      /* somewhere you can't see, away from you */
    if (g->n_mon >= MAX_MON - 4) return;
    if (g->dlvl == 0 && moor_wild_count(g) >= MOOR_MAX_WILD) return;
    for (int t = 0; t < 60; t++) {
        int x = rn2(MAP_W), y = rn2(MAP_H);
        char t = g->tile[y][x];
        if (g->dlvl == 0 ? !moor_wild_ok(g, x, y) : t != T_FLOOR) continue;
        if (mon_at(g, x, y)) continue;
        if (abs(x - g->px) + abs(y - g->py) < 10 || can_see_spot(g, x, y)) continue;
        spawn_monster(g, x, y, 0);
        return;
    }
}
static int hero_moveamt(const Game *g) {   /* allmain.c: encumbrance slows the hero */
    int m = NORMAL_SPEED;
    switch (encumbrance(g)) {
    case 0: break;
    case 1: m -= m / 4; break;
    case 2: m -= m / 2; break;
    case 3: m -= m * 3 / 4; break;
    default: m -= m * 7 / 8; break;
    }
    return m;
}
void run_world(Game *g) {
    g->movement -= NORMAL_SPEED;
    for (;;) {
        int any;
        do {
            any = movemon(g);
            if (g->movement >= NORMAL_SPEED) break;
        } while (any && g->state == STATE_PLAY);
        if (g->state != STATE_PLAY || g->movement >= NORMAL_SPEED) break;
        if (!any) {
            for (int i = 0; i < g->n_mon; i++) if (g->mon[i].alive) g->mon[i].movement += mcalcmove(SPECIES[g->mon[i].sp].speed);
            g->movement += hero_moveamt(g);
            g->turn++;
            regen_hp(g);
            turn_effects(g);
            if (!game_test_map && !rn2(g->dlvl == 0 ? 200 : 70)) spawn_far(g);   /* allmain.c: new arrivals; rarer on the moor */
        }
    }
}

static int awake_adjacent(Game *g) {
    for (int d = 0; d < 4; d++) {
        Monster *m = mon_at(g, g->px + DIR_DX[d], g->py + DIR_DY[d]);
        if (m && !m->asleep && !m->flee) return 1;
    }
    return 0;
}
/* spend n hero actions (eating, putting on armour); stops early if interruptible and
   something attacks or stands next to you. Returns how many were spent. */
int pass_turns(Game *g, int n, int interruptible) {
    for (int i = 0; i < n; i++) {
        int hp0 = g->hp;
        run_world(g);
        if (g->state != STATE_PLAY) return i + 1;
        if (interruptible && i + 1 < n && (g->hp < hp0 || awake_adjacent(g))) return i + 1;
    }
    return n;
}
static void update_alerts(Game *g) {
    int f = g->facing, l = (f + 3) & 3, r = (f + 1) & 3, b = (f + 2) & 3;
    Monster *m;
    m = mon_at(g, g->px + DIR_DX[l], g->py + DIR_DY[l]); g->alert_l = m ? SPECIES[m->sp].sym : 0;
    m = mon_at(g, g->px + DIR_DX[r], g->py + DIR_DY[r]); g->alert_r = m ? SPECIES[m->sp].sym : 0;
    m = mon_at(g, g->px + DIR_DX[b], g->py + DIR_DY[b]); g->alert_b = m ? SPECIES[m->sp].sym : 0;
}

static void after_action(Game *g) {
    /* asleep or fainted: the world goes on without you */
    if (g->helpless > 0 && g->state == STATE_PLAY) {
        while (g->helpless > 0 && g->state == STATE_PLAY) { g->helpless--; run_world(g); }
        if (g->state == STATE_PLAY) pline(g, "You can move again.");
    }
    game_update_vision(g);
    update_alerts(g);
}

void game_command(Game *g, int cmd) { game_input(g, cmd, 0); }

void game_input(Game *g, int cmd, int ch) {
    g->fx_hit = 0; g->fx_hurt = 0; g->fx_killed = 0; g->fx_fly = 0;   /* effects belong to one input */
    /* a key while --More-- is showing just pages the messages */
    if (g->msg_cur < g->n_msgs && msg_page_end(g) < g->n_msgs) {
        g->msg_cur = msg_page_end(g);
        return;
    }
    if (g->state == STATE_DEAD) {
        if (cmd == CMD_QUIT) { g->quit = 1; return; }
        uint64_t seed = g->seed + 1;
        int mm = g->show_minimap;
        game_init(g, seed);
        g->show_minimap = mm;
        update_alerts(g);
        return;
    }
    if (g->show_fullmap || g->show_history) {
        g->show_fullmap = 0; g->show_history = 0;
        if (cmd != CMD_QUIT) return;
    }
    if (g->ui_mode == UI_NONE && cmd == CMD_NONE && ch == 27) {   /* Esc: the game menu */
        g->n_msgs = 0; g->msg_cur = 0;
        game_menu(g);
        return;
    }
    if (g->ui_mode == UI_TALK) {          /* a conversation takes every key, and no time */
        g->n_msgs = 0; g->msg_cur = 0;
        talk_key(g, cmd, ch);
        after_action(g);
        return;
    }
    if (g->ui_mode != UI_NONE) {          /* a prompt or menu takes the raw key */
        g->n_msgs = 0; g->msg_cur = 0;
        items_ui_key(g, ch);
        after_action(g);
        return;
    }
    g->n_msgs = 0; g->msg_cur = 0;
    int took = 0;
    switch (cmd) {
    case CMD_FWD:      took = try_step(g, g->facing); break;
    case CMD_BACK:     took = try_step(g, (g->facing + 2) & 3); break;
    case CMD_STRAFE_L: took = try_step(g, (g->facing + 3) & 3); break;
    case CMD_STRAFE_R: took = try_step(g, (g->facing + 1) & 3); break;
    case CMD_TURN_L:   g->facing = (g->facing + 3) & 3; break;
    case CMD_TURN_R:   g->facing = (g->facing + 1) & 3; break;
    case CMD_FIGHT: {
        Monster *m = mon_at(g, g->px + DIR_DX[g->facing], g->py + DIR_DY[g->facing]);
        if (m && m->npc) pline(g, "You can't bring yourself to strike %s.", npc_label(m->npc));
        else if (m) { hero_attack(g, m); took = 1; }
        else { pline(g, "You swing at empty air."); took = 1; }
        break;
    }
    case CMD_OPEN:     took = door_ahead(g, 1); break;
    case CMD_CLOSE:    took = door_ahead(g, 0); break;
    case CMD_WAIT:     took = 1; break;
    case CMD_SEARCH:   took = search(g); break;
    case CMD_KICK:     took = kick(g); break;
    case CMD_USE: {    /* Enter: items under you first, then stairs, then the door ahead */
        char here = game_tile(g, g->px, g->py);
        if (floor_count(g, g->px, g->py) > 0) items_command(g, CMD_PICKUP);
        else if (here == T_GATE) took = use_gate(g);
        else if (here == T_DOWN || here == T_UP) took = use_stairs(g, here == T_DOWN);
        else if (mon_at(g, g->px + DIR_DX[g->facing], g->py + DIR_DY[g->facing]) &&
                 mon_at(g, g->px + DIR_DX[g->facing], g->py + DIR_DY[g->facing])->npc)
            talk_start(g, mon_at(g, g->px + DIR_DX[g->facing], g->py + DIR_DY[g->facing]));
        else if (game_tile(g, g->px + DIR_DX[g->facing], g->py + DIR_DY[g->facing]) == T_DOOR_C)
            took = door_ahead(g, 1);
        else items_command(g, CMD_PICKUP);   /* "There is nothing here to pick up." */
        break;
    }
    case CMD_LOOK:     look(g); break;
    case CMD_MINIMAP:  g->show_minimap = !g->show_minimap; break;
    case CMD_FULLMAP:  g->show_fullmap = 1; break;
    case CMD_HISTORY:  g->show_history = 1; break;
    case CMD_QUIT:     g->quit = 1; break;
    case CMD_UP:       took = use_stairs(g, 0); break;
    case CMD_DOWN:     took = use_stairs(g, 1); break;
    case CMD_INV: case CMD_PICKUP: case CMD_DROP: case CMD_EAT: case CMD_QUAFF: case CMD_READ:
    case CMD_WIELD: case CMD_WEAR: case CMD_TAKEOFF: case CMD_LOOKHERE: case CMD_DISCO: case CMD_THROW:
        items_command(g, cmd); break;      /* spends its own time */
    default: break;
    }
    if (took) {
        run_world(g);
        if (g->brush && g->state == STATE_PLAY && (cmd == CMD_FWD || cmd == CMD_BACK || cmd == CMD_STRAFE_L || cmd == CMD_STRAFE_R))
            run_world(g);
    }
    after_action(g);
}
