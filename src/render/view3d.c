/* render/view3d.c - first-person view: grid raycaster with procedural textures,
   letter billboards for monsters and items, then the "hand-drawn" style pass
   (error-diffusion dither into per-material colour ramps, plus ink outlines). */
#include "view3d.h"
#include "noise.h"
#include "palette.h"
#include "font5x8.h"
#define TILES_WANT_PIXELS
#include "tiles.h"
#include "../core/monst.h"
#include <math.h>
#include <string.h>

#define MAXW SCR_W
static float  G_lum[VIEW_H][MAXW];
static uint8_t G_mat[VIEW_H][MAXW];
static float  G_z[VIEW_H][MAXW];
static uint32_t G_oid[VIEW_H][MAXW];
static float  G_err[2][MAXW + 2];
static int16_t G_fix[VIEW_H][MAXW];   /* >= 0: a fixed palette index (creature tiles), drawn as is */

int render_ascii_creatures = 0;
/* tiles.h lists every species in SPECIES order, then the townsfolk in talk.c order */
#define N_TOWNSFOLK 4
_Static_assert(TILE_COUNT == SP_COUNT + N_TOWNSFOLK, "assets/tiles/creatures.txt must have a tile per species and townsperson");
static int tile_of(const Thing *e) {
    if (!e->is_monster || e->sp < 0 || e->sp >= SP_COUNT) return -1;
    if (e->npc >= 1 && e->npc <= N_TOWNSFOLK) return SP_COUNT - 1 + e->npc;
    return e->sp;
}
static const uint8_t BAYER2[2][2] = { { 0, 2 }, { 3, 1 } };

/* per-look shape: brick rows per wall, bricks per square, floor slabs per square, beams, moss */
typedef struct { float rows, bw, fs; int beams, moss; } Look;
static const Look LOOKS[THEME_COUNT] = {
    { 5, 2,    2,    1, 0 },   /* sandstone */
    { 4, 1.5f, 1.5f, 1, 0 },   /* granite: big blocks, big flags */
    { 5, 2,    2,    0, 1 },   /* mossy: rough ceiling, moss low on the walls, damp floor */
    { 7, 3,    3,    1, 0 },   /* brick: small bricks, small tiles */
};
static Look TH = { 5, 2, 2, 1, 0 };

int view3d_theme(const Game *g) {
    if (g->dlvl == 0) return 1;            /* town walls are grey granite */
    if (g->dlvl <= 1) return 0;
    int t = (int)((g->dlvl - 1 + g->seed % THEME_COUNT) % THEME_COUNT);
    if (g->dlvl == 2 && t == 0) t = 1;
    return t;
}

static int OUT;   /* drawing the overworld */
static float light_at(const Game *g, int cx, int cy, float z) {
    if (OUT) return 1.0f / (1 + 0.0015f * z * z);      /* daylight, a little haze far off */
    int lit = (cx >= 0 && cy >= 0 && cx < MAP_W && cy < MAP_H) ? g->lit[cy][cx] : 0;
    if (lit) return 0.95f / (1 + 0.03f * z * z);
    float l = 1.1f / (1 + 0.1f * z + 0.3f * z * z);
    return l > 0.9f ? 0.9f : l;
}
static float fracf(float x) { return x - floorf(x); }

/* ---- textures: return luminance 0..1 and set material ---- */
static float house_tex(float u, float v, int mx, int my, uint8_t *mat) {
    /* plaster between dark timbers, a small window in the upper half */
    *mat = M_PLASTER;
    float lum = 0.72f + 0.16f * (fbm(u * 8 + mx * 3, v * 8 + my * 5, 3) - 0.5f);
    float br = fabsf((u < 0.5f ? u : 1 - u) * 2 - (v - 0.06f) / 0.44f);       /* knee braces */
    int timber = u < 0.07f || u > 0.93f || v < 0.07f || v > 0.93f || fabsf(v - 0.5f) < 0.035f ||
                 (v < 0.5f && br < 0.09f && (u < 0.32f || u > 0.68f));
    int win = u > 0.36f && u < 0.64f && v > 0.6f && v < 0.84f && (mx + my) % 3 != 0;
    if (timber) { *mat = M_WOOD; lum = 0.3f + 0.15f * (fbm(u * 3, v * 30 + mx, 2) - 0.5f); }
    else if (win) {
        *mat = M_IRON; lum = 0.12f;
        if (fabsf(u - 0.5f) < 0.02f || fabsf(v - 0.72f) < 0.02f) { *mat = M_WOOD; lum = 0.35f; }
        else if (u < 0.45f && v > 0.74f) lum = 0.35f;                           /* glint */
    } else if (u > 0.33f && u < 0.67f && v > 0.57f && v < 0.87f) { *mat = M_WOOD; lum = 0.32f; }   /* frame */
    return lum;
}
static float wall_tex(float u, float v, int mx, int my, char tile, uint8_t *mat, int *door_inner) {
    *mat = M_STONE; *door_inner = 0;
    float r = floorf(v * TH.rows), fv = v * TH.rows - r;
    float off = hash3((int)r, mx * 7 + my * 13, 1) * 0.6f;
    float s = u * TH.bw + off, bi = floorf(s), fu = s - bi;
    float base = 0.52f + 0.22f * (hash3((int)bi, (int)r, mx * 31 + my * 17) - 0.5f);
    float t = base + 0.28f * (fbm(u * 9 + mx * 3, v * 9 + my * 5, 3) - 0.5f);
    if (fv > 0.78f) t += 0.14f;
    if (fv < 0.22f) t -= 0.16f;
    if (fu < 0.12f) t += 0.08f;
    if (fu > 0.88f) t -= 0.12f;
    int crack = fabsf(vnoise(u * 5 + mx * 11, v * 9 + my * 7) - 0.5f) < 0.014f &&
                vnoise(u * 3 + mx * 5 + 40, v * 3 + my * 3) > 0.62f;
    int mortar = fu < 0.035f || fu > 0.965f || fv < 0.05f || fv > 0.95f;
    float lum = (mortar || crack) ? 0.06f : t;
    if (TH.moss) {   /* dark moss creeping up from the floor */
        float m = fbm(u * 4 + mx * 7, v * 6 + my * 3, 3);
        if (m > 0.5f && v < 0.15f + 0.5f * (m - 0.5f) * 2) lum *= 0.62f;
    }
    if (tile == T_HOUSE || (OUT && tile == T_DOOR_C)) lum = house_tex(u, v, mx, my, mat);
    if (tile == T_DOOR_C) {
        int inner = u > 0.16f && u < 0.84f && v < 0.84f;
        int frame = u > 0.12f && u < 0.88f && v < 0.88f && !inner;
        if (inner) {
            *door_inner = 1;
            float pu = (u - 0.16f) / 0.68f * 5, pl = floorf(pu), pf = pu - pl;
            float gr = 0.55f + 0.25f * (fbm(u * 40, v * 3, 3) - 0.5f) + 0.1f * (hash3((int)pl, 3, 0) - 0.5f);
            if (pf < 0.07f || pf > 0.95f) gr = 0.08f;
            lum = gr; *mat = M_WOOD;
            if (fabsf(v - 0.22f) < 0.035f || fabsf(v - 0.62f) < 0.035f) {
                lum = 0.55f + 0.2f * vnoise(u * 30, v * 30); *mat = M_IRON;
                if (fabsf(pf - 0.5f) < 0.08f) lum = 0.95f;
            }
            if ((u - 0.72f) * (u - 0.72f) + (v - 0.42f) * (v - 0.42f) < 0.0012f) { lum = 0.95f; *mat = M_IRON; }
            if (v < 0.02f) lum = 0.05f;
        } else if (frame) {
            lum = 0.42f + 0.2f * (fbm(u * 12, v * 12, 3) - 0.5f); *mat = OUT ? M_WOOD : *mat;
        }
    }
    return lum;
}
static float floor_tex(float wx, float wy, char tile, uint8_t *mat, uint32_t *oid) {
    *mat = M_FLOOR; *oid = 1;
    float r = floorf(wy * TH.fs), fv = wy * TH.fs - r;
    float off = hash3((int)r, 5, 0) * 0.7f;
    float q = wx * TH.fs + off, bi = floorf(q), fu = q - bi;
    float t = 0.5f + 0.2f * (hash3((int)bi, (int)r, 9) - 0.5f) + 0.3f * (fbm(wx * 7, wy * 7, 3) - 0.5f);
    float lum = (fu < 0.05f || fu > 0.95f || fv < 0.06f || fv > 0.94f) ? 0.08f : t;
    if (TH.moss && fbm(wx * 1.3f + 11, wy * 1.3f + 5, 3) > 0.62f) lum *= 0.72f;   /* damp patches */
    if (tile == T_DOWN || tile == T_UP) {
        float lx = fracf(wx), ly = fracf(wy);
        if (lx > 0.1f && lx < 0.9f && ly > 0.1f && ly < 0.9f) {
            float tt = (ly - 0.1f) / 0.8f;           /* steps run north-south */
            float sv = (1 - tt) * 4, st = floorf(sv), sf = sv - st;
            if (tile == T_DOWN) lum = sf < 0.18f ? 0.6f - st * 0.13f : 0.18f - st * 0.04f;
            else                lum = sf < 0.18f ? 0.25f + st * 0.12f : 0.5f + st * 0.1f;
            *mat = M_STONE; *oid = 5;
        }
    }
    return lum;
}
static float ceil_tex(float wx, float wy, uint8_t *mat) {
    float m = fabsf(fracf(wy) - 0.5f);
    int beam = TH.beams && m < 0.09f;
    float lum = beam ? 0.5f + 0.2f * (fbm(wx * 30, wy * 2, 2) - 0.5f) : 0.35f + 0.25f * (fbm(wx * 5, wy * 5, 3) - 0.5f);
    if (TH.beams && fabsf(m - 0.09f) < 0.015f) lum = 0.05f;
    *mat = beam ? M_WOOD : M_CEIL;
    return lum * 0.75f;
}

/* ---- outdoors ---- */
static int roadish(char t) { return t == T_ROAD || t == T_DOWN || t == T_GATE; }
static float ground_tex(const Game *g, float wx, float wy, uint8_t *mat, uint32_t *oid) {
    int cx = (int)floorf(wx), cy = (int)floorf(wy);
    int inb = cx >= 0 && cy >= 0 && cx < MAP_W && cy < MAP_H;
    char t = inb ? g->tile[cy][cx] : T_GRASS;
    *oid = 1;
    if (inb && (g->flags[cy][cx] & F_INDOOR)) {            /* plank floor under a roof */
        *mat = M_WOOD;
        float r = floorf(wy * 4), fv = wy * 4 - r;
        float l = 0.5f + 0.12f * (hash3((int)r, (int)floorf(wx * 1.3f + r * 0.37f), 3) - 0.5f) + 0.15f * (fbm(wx * 20, wy * 3, 2) - 0.5f);
        return fv < 0.08f ? 0.12f : l;
    }
    if (t == T_DOWN) return floor_tex(wx, wy, t, mat, oid);
    if (t == T_WATER) {
        *mat = M_WATER; *oid = 6;
        float rip = sinf(wx * 4.5f + wy * 1.5f + fbm(wx * 1.5f, wy * 1.5f, 3) * 7);
        float l = 0.5f + 0.18f * rip + 0.1f * (fbm(wx * 3, wy * 3, 2) - 0.5f);
        if (rip > 0.93f && hash3((int)(wx * 9), (int)(wy * 9), 4) > 0.5f) l = 0.95f;   /* glints */
        return l;
    }
    float fx = wx - cx, fy = wy - cy;
    if (roadish(t)) {
        /* dirt, ragged where it meets grass */
        float edge = 0.08f + 0.1f * vnoise(wx * 6, wy * 6);
        int grass = (!roadish(game_tile(g, cx - 1, cy)) && fx < edge) || (!roadish(game_tile(g, cx + 1, cy)) && fx > 1 - edge) ||
                    (!roadish(game_tile(g, cx, cy - 1)) && fy < edge) || (!roadish(game_tile(g, cx, cy + 1)) && fy > 1 - edge);
        if (!grass) {
            *mat = M_DIRT;
            float l = 0.55f + 0.2f * (fbm(wx * 4, wy * 4, 3) - 0.5f);
            if (hash3((int)floorf(wx * 12), (int)floorf(wy * 12), 7) < 0.05f) l = 0.25f;   /* stones */
            int ns = roadish(game_tile(g, cx, cy - 1)) || roadish(game_tile(g, cx, cy + 1));
            float across = ns ? fx : fy, wob = 0.03f * sinf((ns ? wy : wx) * 3);
            if (fabsf(across - 0.3f - wob) < 0.06f || fabsf(across - 0.7f - wob) < 0.06f) l -= 0.14f;   /* cart ruts */
            return l;
        }
    }
    *mat = M_GRASS;
    float l = 0.56f + 0.22f * (fbm(wx * 2.5f, wy * 2.5f, 3) - 0.5f) + 0.22f * (hash3((int)floorf(wx * 18), (int)floorf(wy * 18), 5) - 0.5f);
    if (t == T_BRUSH) {
        *mat = M_LEAF;
        l = 0.42f + 0.3f * (fbm(wx * 7, wy * 7, 3) - 0.5f);
        if (vnoise(wx * 9, wy * 9) > 0.7f) l = 0.72f;          /* tufts */
    }
    return l;
}
#define SUN_A 2.5f   /* the sun hangs a little east of south */
/* the skyline for one screen column: far mountain height, which way the slope faces, hill height */
typedef struct { float ca, sa, mh, hh; int lit; } Skyline;
static Skyline skyline(float a) {
    Skyline k; k.ca = cosf(a); k.sa = sinf(a);
    k.mh = 6 + 46 * (fbm(k.ca * 1.6f + 7, k.sa * 1.6f + 3, 4) - 0.25f);
    float mh2 = 6 + 46 * (fbm(cosf(a + 0.02f) * 1.6f + 7, sinf(a + 0.02f) * 1.6f + 3, 4) - 0.25f);
    k.lit = mh2 <= k.mh;
    k.hh = 4 + 10 * fbm(k.ca * 3.5f + 2, k.sa * 3.5f + 9, 3);
    return k;
}
static float sky_px(const Skyline *k, float a, float fa, float hgt, float cy, float f, uint8_t *mat, uint32_t *oid, float *z) {
    float ca = k->ca, sa = k->sa, mh = k->mh, hh = k->hh;
    if (hgt < hh) {
        *mat = M_GRASS; *oid = 5; *z = 9e6f;
        return 0.3f + 0.15f * (fbm(a * 20, hgt * 0.3f, 2) - 0.5f) + 0.15f * hgt / hh;
    }
    if (hgt < mh) {
        *mat = M_MOUNT; *oid = 4; *z = 9e7f;
        float l = 0.5f + (k->lit ? 0.12f : -0.14f) + 0.12f * (fbm(a * 30, hgt * 0.2f, 2) - 0.5f);
        if (mh > 24 && hgt > mh - 4 - 4 * vnoise(a * 40, 1)) l = 0.97f;    /* snow on the high tops */
        return l;
    }
    *z = 1e9f; *oid = 3; *mat = M_SKY;
    /* measure the sun in screen pixels (not in angle), so it stays round across the view */
    float rel = remainderf(SUN_A - fa, 6.2831853f), sy = cy * 0.62f;
    float dsx = fabsf(rel) < 1.2f ? f * (tanf(remainderf(a - fa, 6.2831853f)) - tanf(rel)) : 1e9f;
    float dsy = hgt - sy, ds = sqrtf(dsx * dsx + dsy * dsy);
    if (ds < 9) { *mat = M_LETTER0 + CLR_YELLOW; *oid = 7; return ds < 7.5f ? 0.97f : 0.75f; }
    float t = hgt / cy;
    float l = 0.82f - 0.45f * t;
    float c = fbm(ca * 2.2f + hgt * 0.025f, sa * 2.2f - hgt * 0.015f, 4) + 0.15f * (fbm(a * 9, hgt * 0.12f, 2) - 0.5f);
    if (c > 0.6f) l = 0.93f + (c > 0.66f ? 0.05f : 0);
    else if (c > 0.56f) l = 0.74f;
    return l;
}
/* a tree on square (tx,ty), seen at depth z with screen centre sxc */
/* pine: four drooping tiers of needles on a short trunk */
static int pine_px(float lx, float ly, float sd, uint8_t *m, float *l) {
    for (int i = 3; i >= 0; i--) {
        float b = 0.22f + i * 0.33f, t = b + 0.6f;
        if (ly < b || ly > t) continue;
        float fr = (ly - b) / (t - b);
        float hw = 0.44f * (1 - i * 0.19f) * (1 - fr) * (1 + 0.22f * (vnoise(lx * 14 + sd, ly * 22) - 0.5f));
        if (fabsf(lx) > hw) continue;
        *m = M_LEAF;
        *l = 0.42f - 0.24f * (1 - fr) * (1 - fr) * (1 - fr) - 0.3f * lx + 0.12f * (fbm(lx * 10 + sd, ly * 10, 2) - 0.5f);
        if (fabsf(lx) > hw - 0.03f) *l -= 0.1f;
        return 1;
    }
    if (fabsf(lx) < 0.05f && ly < 0.4f) { *m = M_WOOD; *l = 0.3f - (lx > 0.01f ? 0.1f : 0); return 1; }
    return 0;
}
/* birch: a pale trunk with dark marks under a small, light crown */
static int birch_px(float lx, float ly, float sd, uint8_t *m, float *l) {
    float cr = (lx / 0.34f) * (lx / 0.34f) + ((ly - 1.02f) / 0.36f) * ((ly - 1.02f) / 0.36f);
    float edge = 1 + 0.5f * (fbm(lx * 6 + sd, ly * 6, 3) - 0.5f);
    if (cr < edge) {
        *m = M_LEAF;
        *l = 0.66f + 0.3f * (fbm(lx * 12 + sd, ly * 12, 2) - 0.5f) - 0.3f * lx + 0.2f * (ly - 1.0f);
        if (cr > edge - 0.12f) *l -= 0.15f;
        return 1;
    }
    if (fabsf(lx + 0.015f * sinf(ly * 7)) < 0.045f && ly < 0.95f) {
        *m = M_PLASTER;
        *l = vnoise(lx * 30 + sd, ly * 18) > 0.72f ? 0.12f : 0.88f - (lx > 0.01f ? 0.2f : 0);
        return 1;
    }
    return 0;
}
static void draw_tree(int tx, int ty, float z, float sxc, float f, float cy, int vw, uint32_t oid) {
    int kind = game_tree_kind(tx, ty);
    float hgt = kind == TREE_PINE ? 1.75f : kind == TREE_BIRCH ? 1.42f : 1.35f;
    float sc = 0.85f + 0.3f * hash3(tx, ty, 11);
    float ph = f * hgt * sc / z, pw = f * (kind == TREE_PINE ? 0.9f : 1.0f) * sc / z;
    float bot = cy + f * 0.5f / z;
    int x0 = (int)floorf(sxc - pw / 2), x1 = (int)ceilf(sxc + pw / 2), y0 = (int)floorf(bot - ph);
    float li = 1.0f / (1 + 0.0015f * z * z);
    float sd = (float)(tx * 13 + ty * 7);
    for (int y = y0 < 0 ? 0 : y0; y < VIEW_H && y < (int)bot; y++) {
        float ly = (bot - (y + 0.5f)) / ph * hgt;               /* height above ground, in squares */
        for (int x = x0 < 0 ? 0 : x0; x < vw && x <= x1; x++) {
            if (z >= G_z[y][x]) continue;
            float lx = (x + 0.5f - sxc) / pw;                      /* -0.5..0.5 */
            float cr = (lx / 0.47f) * (lx / 0.47f) + ((ly - 0.88f) / 0.42f) * ((ly - 0.88f) / 0.42f);
            float edge = 1 + 0.45f * (fbm(lx * 5 + sd, ly * 5, 3) - 0.5f);
            uint8_t m; float l;
            if (kind == TREE_PINE) { if (!pine_px(lx, ly, sd, &m, &l)) continue; }
            else if (kind == TREE_BIRCH) { if (!birch_px(lx, ly, sd, &m, &l)) continue; }
            else if (cr < edge) {
                m = M_LEAF;
                l = 0.55f + 0.35f * (fbm(lx * 8 + sd, ly * 8, 3) - 0.5f) - 0.35f * lx + 0.25f * (ly - 0.88f);
                if (cr > edge - 0.12f) l -= 0.15f;
            } else if (fabsf(lx + 0.02f * sinf(ly * 9)) < 0.07f - 0.03f * ly && ly < 0.7f) {
                m = M_WOOD;
                l = 0.38f + 0.15f * (vnoise(lx * 40, ly * 6 + sd) - 0.5f) - (lx > 0.02f ? 0.12f : 0);
            } else continue;
            G_lum[y][x] = l * li; G_mat[y][x] = m; G_z[y][x] = z; G_oid[y][x] = oid;
        }
    }
}

/* a gate (scroll of return): an upright oval of blue light with a slow swirl inside */
static void draw_gate(int gx, int gy, float z, float sxc, float f, float cy, int vw, uint32_t oid) {
    float ph = f * 1.0f / z, pw = f * 0.8f / z, bot = cy + f * 0.5f / z;
    int x0 = (int)floorf(sxc - pw / 2), x1 = (int)ceilf(sxc + pw / 2), y0 = (int)floorf(bot - ph);
    for (int y = y0 < 0 ? 0 : y0; y < VIEW_H && y < (int)bot; y++) {
        float ly = (bot - (y + 0.5f)) / ph;                    /* 0..1 */
        for (int x = x0 < 0 ? 0 : x0; x < vw && x <= x1; x++) {
            if (z >= G_z[y][x]) continue;
            float lx = (x + 0.5f - sxc) / pw;
            float ex = lx / 0.42f, ey = (ly - 0.52f) / 0.46f, r = sqrtf(ex * ex + ey * ey);
            if (r > 1.0f) continue;
            float l;
            if (r > 0.86f) l = 0.95f - 0.3f * (r - 0.86f) / 0.14f;                   /* bright rim */
            else {
                float a = atan2f(ey, ex);
                l = 0.42f + 0.28f * sinf(a * 3 + r * 9 + gx + gy) + 0.12f * (fbm(ex * 4 + gx, ey * 4 + gy, 2) - 0.5f);
            }
            G_lum[y][x] = l; G_mat[y][x] = M_LETTER0 + CLR_BLUE; G_z[y][x] = z; G_oid[y][x] = oid;
        }
    }
}

static float glyph_sample(char ch, float gx, float gy) {
    /* bilinear sample of the 5x8 glyph, for smooth outlines when scaled up */
    if (ch < 32 || ch > 126) return 0;
    const uint8_t *G = FONT5X8[ch - 32];
    gx -= 0.5f; gy -= 0.5f;
    int x0 = (int)floorf(gx), y0 = (int)floorf(gy);
    float fx = gx - x0, fy = gy - y0, acc = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        int x = x0 + i, y = y0 + j;
        float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
        if (x >= 0 && x < 5 && y >= 0 && y < 8 && (G[y] >> (4 - x) & 1)) acc += w;
    }
    return acc;
}

void view3d_draw(const Game *g, uint8_t fb[SCR_H][SCR_W], int vw) {
    TH = LOOKS[view3d_theme(g)];
    OUT = g->dlvl == 0;
    const float f = vw >= 300 ? 125.0f : 105.0f;
    const float cx = vw / 2.0f, cy = VIEW_H / 2.0f;
    float fwx = DIR_DX[g->facing], fwy = DIR_DY[g->facing];
    float rgx = -fwy, rgy = fwx;
    float camx = g->px + 0.5f - fwx * 0.35f, camy = g->py + 0.5f - fwy * 0.35f;

    for (int x = 0; x < vw; x++) {
        float dx = (x + 0.5f - cx) / f;
        float rdx = fwx + rgx * dx, rdy = fwy + rgy * dx;
        int mx = (int)floorf(camx), my = (int)floorf(camy), lastx = mx, lasty = my;
        float ddx = rdx != 0 ? fabsf(1 / rdx) : 1e30f, ddy = rdy != 0 ? fabsf(1 / rdy) : 1e30f;
        int stx, sty; float sdx, sdy;
        if (rdx < 0) { stx = -1; sdx = (camx - mx) * ddx; } else { stx = 1; sdx = (mx + 1 - camx) * ddx; }
        if (rdy < 0) { sty = -1; sdy = (camy - my) * ddy; } else { sty = 1; sdy = (my + 1 - camy) * ddy; }
        int side = 0, open = 0; char t = T_WALL;
        for (int k = 0; k < 96; k++) {
            lastx = mx; lasty = my;
            if (sdx < sdy) { sdx += ddx; mx += stx; side = 0; } else { sdy += ddy; my += sty; side = 1; }
            if (OUT && (mx < 0 || my < 0 || mx >= MAP_W || my >= MAP_H)) { open = 1; break; }   /* off to the horizon */
            t = game_tile(g, mx, my);
            if (game_blocks(t)) break;
        }
        float pd = side == 0 ? sdx - ddx : sdy - ddy;
        if (pd < 0.05f) pd = 0.05f;
        float hx = camx + pd * rdx, hy = camy + pd * rdy;
        float u = fracf(side == 0 ? hy : hx);
        if ((side == 0 && rdx > 0) || (side == 1 && rdy < 0)) u = 1 - u;
        float top = cy - f * 0.5f / pd, bot = cy + f * 0.5f / pd;
        if (open) top = bot = cy;
        float ang = g->facing * 1.5707963f + atanf(dx);
        Skyline sk; if (OUT) sk = skyline(ang);
        float wl = light_at(g, lastx, lasty, pd);
        uint32_t woid = 1000u + (uint32_t)(mx * 64 + my * 4 + side);
        for (int y = 0; y < VIEW_H; y++) {
            float sy = y + 0.5f;
            if (sy >= top && sy < bot) {
                float v = (cy - sy) * pd / f + 0.5f;
                uint8_t m; int inner;
                float l = wall_tex(u, v, mx, my, t, &m, &inner);
                G_lum[y][x] = l * wl; G_mat[y][x] = m; G_z[y][x] = pd;
                G_oid[y][x] = woid + (inner ? 7u : 0u);
            } else {
                int isf = sy >= bot;
                float dd = isf ? sy - cy : cy - sy;
                float z = f * 0.5f / dd;
                float wx = camx + z * rdx, wy = camy + z * rdy;
                int cxl = (int)floorf(wx), cyl = (int)floorf(wy);
                uint8_t m; uint32_t o = 2; float l;
                if (OUT && isf) l = ground_tex(g, wx, wy, &m, &o);
                else if (OUT && !(cxl >= 0 && cyl >= 0 && cxl < MAP_W && cyl < MAP_H && (g->flags[cyl][cxl] & F_INDOOR))) {
                    l = sky_px(&sk, ang, g->facing * 1.5707963f, cy - sy, cy, f, &m, &o, &z);
                    G_lum[y][x] = l; G_mat[y][x] = m; G_z[y][x] = z; G_oid[y][x] = o;
                    continue;
                }
                else if (isf) l = floor_tex(wx, wy, game_tile(g, cxl, cyl), &m, &o);
                else l = ceil_tex(wx, wy, &m);
                G_lum[y][x] = l * light_at(g, cxl, cyl, z); G_mat[y][x] = m; G_z[y][x] = z; G_oid[y][x] = o;
            }
        }
    }

    /* trees: far to near, before the letters (a letter is never inside a tree square) */
    if (OUT) {
        static int tq[MAP_W * MAP_H]; static float tz[MAP_W * MAP_H]; int ntr = 0;
        for (int ty = 0; ty < MAP_H; ty++) for (int tx = 0; tx < MAP_W; tx++) {
            if (g->tile[ty][tx] != T_TREE) continue;
            float rx = tx + 0.5f - camx, ry = ty + 0.5f - camy;
            float z = rx * fwx + ry * fwy, xx = rx * rgx + ry * rgy;
            if (z < 0.3f || z > 30 || fabsf(xx) - 0.8f > z * cx / f) continue;
            tq[ntr] = ty * MAP_W + tx; tz[ntr] = z; ntr++;
        }
        for (int a = 1; a < ntr; a++) {           /* insertion sort, far first */
            int q = tq[a]; float zz = tz[a]; int b = a - 1;
            while (b >= 0 && tz[b] < zz) { tq[b + 1] = tq[b]; tz[b + 1] = tz[b]; b--; }
            tq[b + 1] = q; tz[b + 1] = zz;
        }
        for (int k = 0; k < ntr; k++) {
            int tx = tq[k] % MAP_W, ty = tq[k] / MAP_W;
            float rx = tx + 0.5f - camx, ry = ty + 0.5f - camy, xx = rx * rgx + ry * rgy;
            draw_tree(tx, ty, tz[k], cx + f * xx / tz[k], f, cy, vw, 3000u + (uint32_t)tq[k]);
        }
    }

    /* gates, far to near; a hair behind their square so a letter standing in one shows */
    for (int pass = 0; pass < 1; pass++) {
        int gq[8], ng = 0; float gzs[8];
        for (int ty = 0; ty < MAP_H && ng < 8; ty++) for (int tx = 0; tx < MAP_W && ng < 8; tx++) {
            if (g->tile[ty][tx] != T_GATE) continue;
            float rx = tx + 0.5f - camx, ry = ty + 0.5f - camy, z = rx * fwx + ry * fwy;
            if (z < 0.3f) continue;
            gq[ng] = ty * MAP_W + tx; gzs[ng] = z; ng++;
        }
        for (int k = 0; k < ng; k++) {
            int tx = gq[k] % MAP_W, ty = gq[k] / MAP_W;
            float rx = tx + 0.5f - camx, ry = ty + 0.5f - camy, xx = rx * rgx + ry * rgy;
            draw_gate(tx, ty, gzs[k] + 0.02f, cx + f * xx / gzs[k], f, cy, vw, 4000u + (uint32_t)gq[k]);
        }
    }

    /* billboards: draw far to near */
    static Thing th[MAX_MON + MAX_ITEM];
    int nt = game_things(g, th, MAX_MON + MAX_ITEM);
    int order[MAX_MON + MAX_ITEM]; float dist[MAX_MON + MAX_ITEM]; int n = 0;
    for (int i = 0; i < nt; i++) {
        float rx = th[i].x + 0.5f - camx, ry = th[i].y + 0.5f - camy;
        float z = rx * fwx + ry * fwy;
        if (z < 0.3f) continue;
        order[n] = i; dist[n] = z; n++;
    }
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++)
        if (dist[b] > dist[a]) { float tz = dist[a]; dist[a] = dist[b]; dist[b] = tz; int ti = order[a]; order[a] = order[b]; order[b] = ti; }
    for (int y = 0; y < VIEW_H; y++) for (int x = 0; x < vw; x++) G_fix[y][x] = -1;
    for (int k = 0; k < n; k++) {
        const Thing *e = &th[order[k]];
        float rx = e->x + 0.5f - camx, ry = e->y + 0.5f - camy;
        float z = dist[k], xx = rx * rgx + ry * rgy;
        int ti = render_ascii_creatures ? -1 : tile_of(e);
        if (ti >= 0) {
            /* a 16x16 tile, one square tall, standing on the floor; crisp (nearest) pixels in the
               tile's own colours, dimmed in three steps with distance and darkness */
            float cs = f / 16 / z, sxc = cx + f * xx / z, bot = cy + f * 0.5f / z;
            float ax0 = sxc - 8 * cs, ay0 = bot - 16 * cs;
            float lv = (1.0f - light_at(g, e->x, e->y, z) * 1.1f) * 4;   /* 0 bright .. 2 dim */
            lv = lv < 0 ? 0 : lv > 2 ? 2 : lv;
            int lv0 = (int)lv; float fr = lv - lv0;
            /* tiles face left; mirror one that faces to our right */
            int flip = DIR_DX[e->facing] * rgx + DIR_DY[e->facing] * rgy > 0;
            for (int y = ay0 < 0 ? 0 : (int)ay0; y < VIEW_H && y < (int)bot + 1; y++)
                for (int x = ax0 < 0 ? 0 : (int)ax0; x < vw && x < (int)(ax0 + 16 * cs + 1); x++) {
                    if (z >= G_z[y][x]) continue;
                    float u = (x + 0.5f - ax0) / cs, v = (y + 0.5f - ay0) / cs;
                    if (u < 0 || u >= 16 || v < 0 || v >= 16) continue;
                    int c = TILE_PIX[ti][(int)v][flip ? 15 - (int)u : (int)u];
                    if (!c) continue;
                    int l = lv0 + (lv0 < 2 && fr * 4 > BAYER2[y & 1][x & 1] + 0.5f);
                    G_fix[y][x] = (int16_t)(TILE_BASE + l * 32 + c - 1);
                    G_lum[y][x] = 0.5f; G_mat[y][x] = M_STONE; G_z[y][x] = z; G_oid[y][x] = 50u + (uint32_t)order[k];
                }
            continue;
        }
        float h = e->is_monster ? 0.78f : 0.26f;
        float ph = f * h / z, pw = ph * 5.0f / 8.0f;
        float sxc = cx + f * xx / z, bot = cy + f * 0.5f / z;
        int x0 = (int)floorf(sxc - pw / 2), y0 = (int)floorf(bot - ph);
        float li = light_at(g, e->x, e->y, z) * 1.1f;
        uint8_t m = (uint8_t)(M_LETTER0 + e->colour);
        for (int y = y0 < 0 ? 0 : y0; y < VIEW_H && y < (int)bot; y++)
            for (int x = x0 < 0 ? 0 : x0; x < vw && x < (int)(x0 + pw + 1); x++) {
                if (z >= G_z[y][x]) continue;
                float gx = (x + 0.5f - x0) / pw * 5, gy = (y + 0.5f - y0) / ph * 8;
                if (glyph_sample(e->glyph, gx, gy) < (ph < 24 ? 0.3f : 0.5f)) continue;
                float l = 0.9f - 0.35f * (gy / 8) + 0.15f * (fbm(gx * 2.3f, gy * 2.3f, 2) - 0.5f);
                G_lum[y][x] = l * li; G_mat[y][x] = m; G_z[y][x] = z; G_oid[y][x] = 50u + (uint32_t)order[k];
            }
    }

    /* style pass */
    memset(G_err, 0, sizeof G_err);
    for (int y = 0; y < VIEW_H; y++) {
        float *cur = G_err[y & 1], *nxt = G_err[(y + 1) & 1];
        memset(nxt, 0, sizeof(float) * (MAXW + 2));
        for (int x = 0; x < vw; x++) {
            float l = G_lum[y][x]; if (l < 0) l = 0; if (l > 1) l = 1;
            float v = l * 4 + cur[x + 1];
            int q = (int)lrintf(v); if (q < 0) q = 0; if (q > 4) q = 4;
            float e = v - q;
            cur[x + 2] += e * 7 / 16; nxt[x] += e * 3 / 16; nxt[x + 1] += e * 5 / 16; nxt[x + 2] += e / 16;
            int ink = 0;
            uint32_t o = G_oid[y][x];
#define IS_LETTER(id) ((id) >= 50u && (id) < 1000u)
            if (IS_LETTER(o)) {
                /* letters are never inked themselves, so thin strokes survive */
            } else if ((x + 1 < vw && IS_LETTER(G_oid[y][x + 1])) || (x > 0 && IS_LETTER(G_oid[y][x - 1])) ||
                       (y + 1 < VIEW_H && IS_LETTER(G_oid[y + 1][x])) || (y > 0 && IS_LETTER(G_oid[y - 1][x]))) {
                ink = 1;   /* outline around letters */
            } else if (q < 4) {
                if (x + 1 < vw && G_oid[y][x + 1] != o && G_z[y][x] <= G_z[y][x + 1]) ink = 1;
                if (x > 0 && G_oid[y][x - 1] != o && G_z[y][x] < G_z[y][x - 1]) ink = 1;
                if (y + 1 < VIEW_H && G_oid[y + 1][x] != o && G_z[y][x] <= G_z[y + 1][x]) ink = 1;
                if (y > 0 && G_oid[y - 1][x] != o && G_z[y][x] < G_z[y - 1][x]) ink = 1;
            }
            fb[VIEW_Y + y][x] = ink ? PAL_INK : G_fix[y][x] >= 0 ? (uint8_t)G_fix[y][x] : pal_ramp(G_mat[y][x], q);
        }
    }
}

int view3d_project(const Game *g, int vw, int mx, int my, float h, float *x0, float *y0, float *w, float *ht) {
    const float f = vw >= 300 ? 125.0f : 105.0f;
    const float cx = vw / 2.0f, cy = VIEW_H / 2.0f;
    float fwx = DIR_DX[g->facing], fwy = DIR_DY[g->facing], rgx = -fwy, rgy = fwx;
    float camx = g->px + 0.5f - fwx * 0.35f, camy = g->py + 0.5f - fwy * 0.35f;
    float rx = mx + 0.5f - camx, ry = my + 0.5f - camy;
    float z = rx * fwx + ry * fwy, xx = rx * rgx + ry * rgy;
    if (z < 0.3f) return 0;
    float ph = f * h / z, pw = ph * 5.0f / 8.0f, sxc = cx + f * xx / z, bot = cy + f * 0.5f / z;
    *x0 = sxc - pw / 2; *y0 = bot - ph; *w = pw; *ht = ph;
    return 1;
}
