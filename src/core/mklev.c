/* core/mklev.c - random room-and-corridor levels. The method follows NetHack's
   mklev.c / sp_lev.c (rooms joined in order, then skipping one, then any unjoined,
   then a few extra corridors that may dead-end), described in docs/m4-dungeon.md.
   Clean-room code; numbers adapted to our 48x20 map. */
#include "game_int.h"
#include "monst.h"
#include "rng.h"
#include <string.h>
#include <stdlib.h>

enum { K_STONE, K_WALL, K_CORNER, K_ROOM, K_CORR, K_DOOR, K_SCORR, K_SDOOR };
enum { DS_NODOOR, DS_OPEN, DS_CLOSED, DS_LOCKED };
#define MAXROOM 10

typedef struct { int lx, ly, hx, hy, lit; } Room;    /* interior bounds */
static uint8_t K[MAP_H][MAP_W], DS[MAP_H][MAP_W];
static Room R[MAXROOM];
static int nroom, smeq[MAXROOM];

static int inside(int x, int y) { return x > 0 && y > 0 && x < MAP_W - 1 && y < MAP_H - 1; }

static int try_room(void) {
    int w = rn1(7, 3), h = rn1(3, 2);                 /* interior 3..9 x 2..4 */
    int lx = rn1(MAP_W - 4 - w, 2), ly = rn1(MAP_H - 4 - h, 2);
    int hx = lx + w - 1, hy = ly + h - 1;
    if (hx > MAP_W - 3 || hy > MAP_H - 3) return 0;
    for (int y = ly - 3; y <= hy + 3; y++)            /* keep a stone gap to other rooms */
        for (int x = lx - 3; x <= hx + 3; x++)
            if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H && K[y][x] != K_STONE) return 0;
    for (int y = ly - 1; y <= hy + 1; y++)
        for (int x = lx - 1; x <= hx + 1; x++) {
            int edge_x = x == lx - 1 || x == hx + 1, edge_y = y == ly - 1 || y == hy + 1;
            K[y][x] = edge_x && edge_y ? K_CORNER : edge_x || edge_y ? K_WALL : K_ROOM;
        }
    R[nroom] = (Room){ lx, ly, hx, hy, 0 };
    nroom++;
    return 1;
}
static int cmp_room(const void *a, const void *b) { return ((const Room *)a)->lx - ((const Room *)b)->lx; }

/* a wall square with no door beside it (mklev.c: okdoor / bydoor) */
static int okdoor(int x, int y) {
    if (K[y][x] != K_WALL) return 0;
    for (int d = 0; d < 4; d++) {
        int k = K[y + DIR_DY[d]][x + DIR_DX[d]];
        if (k == K_DOOR || k == K_SDOOR) return 0;
    }
    return 1;
}
static void finddpos(int *cx, int *cy, int xl, int yl, int xh, int yh) {
    int x = rn1(xh - xl + 1, xl), y = rn1(yh - yl + 1, yl);
    if (okdoor(x, y)) { *cx = x; *cy = y; return; }
    for (x = xl; x <= xh; x++) for (y = yl; y <= yh; y++)
        if (okdoor(x, y)) { *cx = x; *cy = y; return; }
    for (x = xl; x <= xh; x++) for (y = yl; y <= yh; y++)
        if (K[y][x] == K_DOOR || K[y][x] == K_SDOOR) { *cx = x; *cy = y; return; }
    *cx = xl; *cy = yh;
}
/* mklev.c: dodoor / dosdoor: 1 in 8 doors are secret; a third have a door, which is
   open 1 time in 5, else locked 1 in 6, else closed; the rest are empty doorways */
static void dodoor(int x, int y) {
    if (K[y][x] == K_DOOR || K[y][x] == K_SDOOR) return;
    if (!rn2(8)) {
        K[y][x] = K_SDOOR;
        DS[y][x] = !rn2(5) ? DS_LOCKED : DS_CLOSED;
        return;
    }
    K[y][x] = K_DOOR;
    if (!rn2(3)) DS[y][x] = !rn2(5) ? DS_OPEN : !rn2(6) ? DS_LOCKED : DS_CLOSED;
    else DS[y][x] = DS_NODOOR;
}
static int passable_k(int k) { return k == K_STONE || k == K_CORR || k == K_SCORR; }
/* sp_lev.c: dig_corridor, in our own words: head for the target, sometimes switching axis
   when the remaining distances allow it, turning when blocked; extra corridors can give up */
static int dig(int xx, int yy, int tx, int ty, int nxcor) {
    int dx = 0, dy = 0;
    if (tx > xx) dx = 1; else if (ty > yy) dy = 1; else if (tx < xx) dx = -1; else dy = -1;
    xx -= dx; yy -= dy;
    int cct = 0;
    while (xx != tx || yy != ty) {
        if (cct++ > 500 || (nxcor && !rn2(35))) return 0;
        xx += dx; yy += dy;
        if (!inside(xx, yy)) return 0;
        if (K[yy][xx] == K_STONE) K[yy][xx] = (nxcor || rn2(100)) ? K_CORR : K_SCORR;
        else if (K[yy][xx] != K_CORR && K[yy][xx] != K_SCORR) return 0;
        int dix = abs(xx - tx), diy = abs(yy - ty);
        if (dix > diy && diy && !rn2(dix - diy + 1)) dix = 0;
        else if (diy > dix && dix && !rn2(diy - dix + 1)) diy = 0;
        if (dy && dix > diy) {
            int ddx = xx > tx ? -1 : 1;
            if (passable_k(K[yy][xx + ddx])) { dx = ddx; dy = 0; continue; }
        } else if (dx && diy > dix) {
            int ddy = yy > ty ? -1 : 1;
            if (passable_k(K[yy + ddy][xx])) { dy = ddy; dx = 0; continue; }
        }
        if (passable_k(K[yy + dy][xx + dx])) continue;
        if (dx) { dx = 0; dy = ty < yy ? -1 : 1; }
        else { dy = 0; dx = tx < xx ? -1 : 1; }
        if (passable_k(K[yy + dy][xx + dx])) continue;
        dy = -dy; dx = -dx;
    }
    return 1;
}
static void join(int a, int b, int nxcor) {          /* mklev.c: join */
    Room *c = &R[a], *t = &R[b];
    int dx = 0, dy = 0, cx, cy, ttx, tty;
    if (t->lx > c->hx) {
        dx = 1;
        finddpos(&cx, &cy, c->hx + 1, c->ly, c->hx + 1, c->hy);
        finddpos(&ttx, &tty, t->lx - 1, t->ly, t->lx - 1, t->hy);
    } else if (t->hy < c->ly) {
        dy = -1;
        finddpos(&cx, &cy, c->lx, c->ly - 1, c->hx, c->ly - 1);
        finddpos(&ttx, &tty, t->lx, t->hy + 1, t->hx, t->hy + 1);
    } else if (t->hx < c->lx) {
        dx = -1;
        finddpos(&cx, &cy, c->lx - 1, c->ly, c->lx - 1, c->hy);
        finddpos(&ttx, &tty, t->hx + 1, t->ly, t->hx + 1, t->hy);
    } else {
        dy = 1;
        finddpos(&cx, &cy, c->lx, c->hy + 1, c->hx, c->hy + 1);
        finddpos(&ttx, &tty, t->lx, t->ly - 1, t->hx, t->ly - 1);
    }
    if (nxcor && K[cy + dy][cx + dx] != K_STONE) return;
    if (okdoor(cx, cy) || !nxcor) dodoor(cx, cy);
    if (!dig(cx + dx, cy + dy, ttx - dx, tty - dy, nxcor)) return;
    if (okdoor(ttx, tty) || !nxcor) dodoor(ttx, tty);
    if (smeq[a] < smeq[b]) smeq[b] = smeq[a]; else smeq[a] = smeq[b];
}
static void makecorridors(void) {                    /* mklev.c: makecorridors */
    for (int a = 0; a < nroom - 1; a++) { join(a, a + 1, 0); if (!rn2(50)) break; }
    for (int a = 0; a < nroom - 2; a++) if (smeq[a] != smeq[a + 2]) join(a, a + 2, 0);
    for (int a = 0, any = 1; any && a < nroom; a++) {
        any = 0;
        for (int b = 0; b < nroom; b++) if (smeq[a] != smeq[b]) { join(a, b, 0); any = 1; }
    }
    if (nroom > 2)
        for (int i = rn2(nroom) + 4; i; i--) {
            int a = rn2(nroom), b = rn2(nroom - 2);
            if (b >= a) b += 2;
            join(a, b, 1);
        }
}

static void room_spot(const Game *g, const Room *r, int *x, int *y) {
    for (int t = 0; t < 50; t++) {
        *x = rn1(r->hx - r->lx + 1, r->lx); *y = rn1(r->hy - r->ly + 1, r->ly);
        if (!mon_at((Game *)g, *x, *y) && g->tile[*y][*x] == T_FLOOR) return;
    }
}
/* can you walk from the up stairs to the down stairs, opening and searching? */
static int connected(const Game *g, int sx, int sy, int tx, int ty) {
    static uint8_t vis[MAP_H][MAP_W]; static int q[MAP_W * MAP_H];
    memset(vis, 0, sizeof vis);
    int h = 0, t = 0; q[t++] = sy * MAP_W + sx; vis[sy][sx] = 1;
    while (h < t) {
        int x = q[h] % MAP_W, y = q[h++] / MAP_W;
        if (x == tx && y == ty) return 1;
        for (int d = 0; d < 4; d++) {
            int nx = x + DIR_DX[d], ny = y + DIR_DY[d];
            if (!inside(nx, ny) || vis[ny][nx]) continue;
            if (g->tile[ny][nx] == T_WALL && !(g->flags[ny][nx] & (F_SDOOR | F_SCORR))) continue;
            vis[ny][nx] = 1; q[t++] = ny * MAP_W + nx;
        }
    }
    return 0;
}

/* builds level `dlvl` into g (tiles, flags, lighting, monsters, objects) */
void mklev(Game *g, int dlvl) {
    for (int attempt = 0; attempt < 30; attempt++) {
        memset(K, K_STONE, sizeof K); memset(DS, 0, sizeof DS);
        nroom = 0;
        for (int tries = 0; tries < 300 && nroom < MAXROOM; tries++) try_room();
        if (nroom < 3) continue;
        qsort(R, (size_t)nroom, sizeof R[0], cmp_room);   /* mklev.c: sort_rooms */
        for (int i = 0; i < nroom; i++) smeq[i] = i;
        makecorridors();
        /* to tiles */
        memset(g->tile, T_WALL, sizeof g->tile); memset(g->flags, 0, sizeof g->flags);
        memset(g->lit, 0, sizeof g->lit); memset(g->seen, 0, sizeof g->seen);
        for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) {
            switch (K[y][x]) {
            case K_ROOM: g->tile[y][x] = T_FLOOR; g->flags[y][x] = F_ROOM; break;
            case K_CORR: g->tile[y][x] = T_FLOOR; break;
            case K_SCORR: g->flags[y][x] = F_SCORR; break;
            case K_SDOOR: g->flags[y][x] = F_SDOOR | (DS[y][x] == DS_LOCKED ? F_LOCKED : 0); break;
            case K_DOOR:
                if (DS[y][x] == DS_NODOOR) { g->tile[y][x] = T_FLOOR; g->flags[y][x] = F_NODOOR; }
                else if (DS[y][x] == DS_OPEN) g->tile[y][x] = T_DOOR_O;
                else { g->tile[y][x] = T_DOOR_C; if (DS[y][x] == DS_LOCKED) g->flags[y][x] = F_LOCKED; }
                break;
            default: break;
            }
        }
        /* lighting (mklev.c: litstate_rnd): mostly lit near the top, darker deeper */
        for (int i = 0; i < nroom; i++) {
            R[i].lit = rnd(1 + dlvl) < 11 && rn2(77);
            if (!R[i].lit) continue;
            for (int y = R[i].ly - 1; y <= R[i].hy + 1; y++)
                for (int x = R[i].lx - 1; x <= R[i].hx + 1; x++) g->lit[y][x] = 1;
        }
        /* stairs in two different rooms */
        int dr = rn2(nroom), ur = rn2(nroom - 1); if (ur >= dr) ur++;
        int dx, dy, ux, uy;
        g->n_mon = 0; g->n_floor = 0;
        room_spot(g, &R[dr], &dx, &dy); g->tile[dy][dx] = T_DOWN;
        room_spot(g, &R[ur], &ux, &uy); g->tile[uy][ux] = T_UP;
        if (!connected(g, ux, uy, dx, dy)) continue;
        /* fill rooms (mklev.c: makelevel): a monster 1 in 3, objects 1 in 3 then 1 in 5 more, gold 1 in 3 */
        for (int i = 0; i < nroom; i++) {
            int x, y;
            if (!rn2(3) && i != ur) { room_spot(g, &R[i], &x, &y); spawn_monster(g, x, y, rn2(3) != 0); }
            if (!rn2(3)) {
                room_spot(g, &R[i], &x, &y); place_random_obj(g, x, y);
                while (!rn2(5)) { room_spot(g, &R[i], &x, &y); place_random_obj(g, x, y); }
            }
            if (!rn2(3)) {
                room_spot(g, &R[i], &x, &y);
                Obj o = mkobj_type(g, O_GOLD); o.x = (int16_t)x; o.y = (int16_t)y; floor_add(g, &o);
            }
        }
        return;
    }
}
