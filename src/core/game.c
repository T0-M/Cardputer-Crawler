/* core/game.c - test level, movement, the speed-based turn loop, monsters and melee.
   Rules follow docs/m2-turn-and-combat.md (NetHack-faithful formulas, clean-room code). */
#include "game.h"
#include "monst.h"
#include "rng.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* ---------- messages ---------- */
void pline(Game *g, const char *fmt, ...) {
    char buf[MSG_LEN];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    if (g->n_msgs < MAX_MSGS) snprintf(g->msgs[g->n_msgs++], MSG_LEN, "%s", buf);
    if (g->n_hist == HIST_LEN) { memmove(g->hist[0], g->hist[1], sizeof g->hist[0] * (HIST_LEN - 1)); g->n_hist--; }
    snprintf(g->hist[g->n_hist++], MSG_LEN, "%s", buf);
}
#define LINE_CHARS 63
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
int game_blocks(char t) { return t == T_WALL || t == T_DOOR_C; }
static Monster *mon_at(Game *g, int x, int y) {
    for (int i = 0; i < g->n_mon; i++)
        if (g->mon[i].alive && g->mon[i].x == x && g->mon[i].y == y) return &g->mon[i];
    return NULL;
}
static const Item *item_at(const Game *g, int x, int y) {
    for (int i = g->n_item - 1; i >= 0; i--)
        if (g->item[i].x == x && g->item[i].y == y) return &g->item[i];
    return NULL;
}
int game_thing_at(const Game *g, int x, int y, Thing *t) {
    Monster *m = mon_at((Game *)g, x, y);
    if (m) { *t = (Thing){ SPECIES[m->sp].sym, SPECIES[m->sp].colour, 1, x, y }; return 1; }
    const Item *it = item_at(g, x, y);
    if (it) { *t = (Thing){ it->glyph, it->colour, 0, x, y }; return 1; }
    return 0;
}
int game_things(const Game *g, Thing *out, int max) {
    int n = 0;
    for (int i = 0; i < g->n_item && n < max; i++)
        if (!mon_at((Game *)g, g->item[i].x, g->item[i].y))
            out[n++] = (Thing){ g->item[i].glyph, g->item[i].colour, 0, g->item[i].x, g->item[i].y };
    for (int i = 0; i < g->n_mon && n < max; i++)
        if (g->mon[i].alive)
            out[n++] = (Thing){ SPECIES[g->mon[i].sp].sym, SPECIES[g->mon[i].sp].colour, 1, g->mon[i].x, g->mon[i].y };
    return n;
}

/* ---------- setup ---------- */
static void add_item(Game *g, char glyph, int colour, int x, int y, const char *name) {
    if (g->n_item >= MAX_ITEM) return;
    Item *it = &g->item[g->n_item++];
    it->glyph = glyph; it->colour = (uint8_t)colour; it->x = x; it->y = y;
    snprintf(it->name, sizeof it->name, "%s", name);
}
static void add_mon(Game *g, int sp, int x, int y, int asleep) {
    if (g->n_mon >= MAX_MON) return;
    Monster *m = &g->mon[g->n_mon++];
    memset(m, 0, sizeof *m);
    m->sp = sp; m->x = x; m->y = y; m->alive = 1; m->asleep = (uint8_t)asleep;
    m->facing = rn2(4);
    int lvl = SPECIES[sp].lvl;
    m->hpmax = m->hp = lvl == 0 ? rnd(4) : dice(lvl, 8);     /* NetHack makemon.c: newmonhp */
    m->movement = NORMAL_SPEED;
}

void game_init(Game *g, uint64_t seed) {
    memset(g, 0, sizeof *g);
    g->seed = seed; rng_seed(seed);
    for (int y = 0; y < MAP_H; y++) {
        size_t n = strlen(LEVEL[y]);
        for (int x = 0; x < MAP_W; x++) g->tile[y][x] = (size_t)x < n ? LEVEL[y][x] : T_WALL;
    }
    for (size_t r = 0; r < sizeof ROOMS / sizeof ROOMS[0]; r++)
        for (int y = ROOMS[r][1]; y <= ROOMS[r][3]; y++)
            for (int x = ROOMS[r][0]; x <= ROOMS[r][2]; x++) g->lit[y][x] = 1;
    g->px = 15; g->py = 17; g->facing = DIR_N; g->movement = NORMAL_SPEED;
    g->hp = g->hpmax = 16; g->pw = g->pwmax = 5; g->ac = 6; g->xl = 1; g->gold = 12; g->dlvl = 1;
    g->st = 16; g->dx = 14; g->wep_dice = 8; g->wep_ench = 1;
    add_mon(g, SP_JACKAL, 15, 13, 1);
    add_mon(g, SP_JACKAL, 17, 13, 1);
    add_mon(g, SP_RAT, 10, 7, 1);
    add_mon(g, SP_NEWT, 8, 2, 1);
    add_mon(g, SP_GNOME, 26, 10, 1);
    add_mon(g, SP_BAT, 27, 3, 1);
    add_item(g, '!', CLR_BLUE, 13, 13, "murky potion");
    add_item(g, ')', CLR_GREY, 18, 15, "dagger");
    add_item(g, '$', CLR_YELLOW, 24, 9, "gold piece");
    add_item(g, '?', CLR_GREY, 9, 2, "scroll");
    pline(g, "Welcome. You stand in a damp passage.");
    game_update_vision(g);
}

/* ---------- formulas (see design note) ---------- */
int mcalcmove(int speed) {            /* NetHack mon.c: mcalcmove, random rounding to 12s */
    int adj = speed % NORMAL_SPEED;
    speed -= adj;
    if (rn2(NORMAL_SPEED) < adj) speed += NORMAL_SPEED;
    return speed;
}
static int abon(const Game *g) {      /* weapon.c: abon (St and Dx, +1 below level 3) */
    int s = g->st < 6 ? -2 : g->st < 8 ? -1 : g->st < 17 ? 0 : 1;
    if (g->xl < 3) s += 1;
    if (g->dx < 4) return s - 3;
    if (g->dx < 6) return s - 2;
    if (g->dx < 8) return s - 1;
    if (g->dx < 14) return s;
    return s + g->dx - 14;
}
static int dbon(const Game *g) { return g->st < 6 ? -1 : g->st < 16 ? 0 : g->st < 18 ? 1 : 2; }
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
    int tmp = 1 + 0 + abon(g) + SPECIES[m->sp].ac + 0 + g->xl + g->wep_ench;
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
static int clear_line(const Game *g, int x0, int y0, int x1, int y1) {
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
static void kill_mon(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    m->alive = 0;
    pline(g, "You kill the %s!", s->name);
    char nm[32]; snprintf(nm, sizeof nm, "%s corpse", s->name);
    add_item(g, '%', s->colour, m->x, m->y, nm);
    hero_gain_xp(g, species_xp(m->sp));
}
static void hero_attack(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    int tmp = hero_to_hit(g, m);
    m->asleep = 0;
    if (tmp > rnd(20)) {
        int dmg = rnd(g->wep_dice) + g->wep_ench + dbon(g);
        if (dmg < 1) dmg = 1;
        m->hp -= dmg;
        if (m->hp <= 0) kill_mon(g, m);
        else pline(g, "You hit the %s!", s->name);
    } else pline(g, "You miss the %s.", s->name);
}
/* returns 1 if the action took time */
static int try_step(Game *g, int dir) {
    int nx = g->px + DIR_DX[dir], ny = g->py + DIR_DY[dir];
    char t = game_tile(g, nx, ny);
    Monster *m = mon_at(g, nx, ny);
    if (m) {
        if (dir == g->facing) { hero_attack(g, m); return 1; }
        pline(g, "You must face the %s to fight it.", SPECIES[m->sp].name);
        return 0;
    }
    if (t == T_WALL) { pline(g, "You bump into the wall."); return 0; }
    if (t == T_DOOR_C) { pline(g, "The door is closed."); return 0; }
    g->px = nx; g->py = ny;
    const Item *it = item_at(g, nx, ny);
    if (it) pline(g, "You see here a %s.", it->name);
    else if (t == T_DOWN) pline(g, "There is a staircase down here.");
    else if (t == T_UP) pline(g, "There is a staircase up here.");
    return 1;
}
static int door_ahead(Game *g, int open) {
    int x = g->px + DIR_DX[g->facing], y = g->py + DIR_DY[g->facing];
    char t = game_tile(g, x, y);
    if (open) {
        if (t == T_DOOR_C) { g->tile[y][x] = T_DOOR_O; pline(g, "The door opens."); return 1; }
        pline(g, t == T_DOOR_O ? "This door is already open." : "You see no door there.");
        return 0;
    }
    if (t == T_DOOR_O) {
        Thing th;
        if (game_thing_at(g, x, y, &th)) { pline(g, "Something's in the way."); return 0; }
        g->tile[y][x] = T_DOOR_C; pline(g, "The door closes."); return 1;
    }
    pline(g, t == T_DOOR_C ? "This door is already closed." : "You see no door there.");
    return 0;
}
static void look(Game *g) {
    int x = g->px + DIR_DX[g->facing], y = g->py + DIR_DY[g->facing];
    Monster *m = mon_at(g, x, y);
    const Item *it = item_at(g, x, y);
    char t = game_tile(g, x, y);
    if (m) pline(g, "%c  a %s%s.", SPECIES[m->sp].sym, m->asleep ? "sleeping " : "", SPECIES[m->sp].name);
    else if (it) pline(g, "%c  a %s.", it->glyph, it->name);
    else if (t == T_WALL) pline(g, "#  a stone wall.");
    else if (t == T_DOOR_C) pline(g, "+  a closed door.");
    else if (t == T_DOOR_O) pline(g, "'  an open door.");
    else if (t == T_DOWN) pline(g, ">  a staircase down.");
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
            if (c == T_WALL || (c == T_DOOR_C && !doors)) continue;
            if (dist_map[ny][nx] <= dist_map[y][x] + 1) continue;
            dist_map[ny][nx] = dist_map[y][x] + 1;
            qx[t] = nx; qy[t++] = ny;
        }
    }
}
static int can_see_hero(const Game *g, const Monster *m) {
    int d = abs(m->x - g->px) + abs(m->y - g->py);
    if (d <= 1) return 1;
    if (d > 8) return 0;
    return clear_line(g, m->x, m->y, g->px, g->py);
}
static void mon_attack(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    int behind = flank_bonus(g->facing, m->x - g->px, m->y - g->py) == 4;
    if (mon_to_hit(g, m) > rnd(20)) {
        int dmg = dice(s->dmg_n, s->dmg_d);
        if (g->ac < 0) { dmg -= rnd(-g->ac); if (dmg < 1) dmg = 1; }
        g->hp -= dmg;
        pline(g, behind ? "The %s %s you from behind!" : "The %s %s!", s->name, s->hitverb);
        if (g->hp <= 0 && g->state == STATE_PLAY) {
            g->state = STATE_DEAD;
            snprintf(g->killer, sizeof g->killer, "killed by a %s", s->name);
            pline(g, "You die...");
        }
    } else pline(g, "The %s misses.", s->name);
}
static void mon_act(Game *g, Monster *m) {
    const Species *s = &SPECIES[m->sp];
    if (m->asleep) {
        if (can_see_hero(g, m) && rn2(3)) m->asleep = 0; else return;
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
    if ((s->flags & MF_ERRATIC) && !rn2(3)) {
        int d = rn2(4), nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
        if (!game_blocks(game_tile(g, nx, ny)) && !mon_at(g, nx, ny) && !(nx == g->px && ny == g->py)) best = d;
    } else {
        int start = rn2(4);
        for (int k = 0; k < 4; k++) {
            int d = (start + k) & 3, nx = m->x + DIR_DX[d], ny = m->y + DIR_DY[d];
            char c = game_tile(g, nx, ny);
            if (c == T_WALL || (c == T_DOOR_C && !(s->flags & MF_DOORS))) continue;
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
static void run_world(Game *g) {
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
            g->movement += NORMAL_SPEED;
            g->turn++;
            regen_hp(g);
        }
    }
}

static void update_alerts(Game *g) {
    int f = g->facing, l = (f + 3) & 3, r = (f + 1) & 3, b = (f + 2) & 3;
    Monster *m;
    m = mon_at(g, g->px + DIR_DX[l], g->py + DIR_DY[l]); g->alert_l = m ? SPECIES[m->sp].sym : 0;
    m = mon_at(g, g->px + DIR_DX[r], g->py + DIR_DY[r]); g->alert_r = m ? SPECIES[m->sp].sym : 0;
    m = mon_at(g, g->px + DIR_DX[b], g->py + DIR_DY[b]); g->alert_b = m ? SPECIES[m->sp].sym : 0;
}

void game_command(Game *g, int cmd) {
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
        if (m) { hero_attack(g, m); took = 1; }
        else { pline(g, "You harmlessly attack thin air."); took = 1; }
        break;
    }
    case CMD_OPEN:     took = door_ahead(g, 1); break;
    case CMD_CLOSE:    took = door_ahead(g, 0); break;
    case CMD_WAIT:     took = 1; break;
    case CMD_LOOK:     look(g); break;
    case CMD_MINIMAP:  g->show_minimap = !g->show_minimap; break;
    case CMD_FULLMAP:  g->show_fullmap = 1; break;
    case CMD_HISTORY:  g->show_history = 1; break;
    case CMD_QUIT:     g->quit = 1; break;
    default: break;
    }
    if (took) run_world(g);
    game_update_vision(g);
    update_alerts(g);
}
