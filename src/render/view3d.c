/* render/view3d.c - first-person view: grid raycaster with procedural textures,
   letter billboards for monsters and items, then the "hand-drawn" style pass
   (error-diffusion dither into per-material colour ramps, plus ink outlines). */
#include "view3d.h"
#include "noise.h"
#include "palette.h"
#include "font5x8.h"
#include <math.h>
#include <string.h>

#define MAXW SCR_W
static float  G_lum[VIEW_H][MAXW];
static uint8_t G_mat[VIEW_H][MAXW];
static float  G_z[VIEW_H][MAXW];
static uint32_t G_oid[VIEW_H][MAXW];
static float  G_err[2][MAXW + 2];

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
    if (g->dlvl <= 1) return 0;
    int t = (int)((g->dlvl - 1 + g->seed % THEME_COUNT) % THEME_COUNT);
    if (g->dlvl == 2 && t == 0) t = 1;
    return t;
}

static float light_at(const Game *g, int cx, int cy, float z) {
    int lit = (cx >= 0 && cy >= 0 && cx < MAP_W && cy < MAP_H) ? g->lit[cy][cx] : 0;
    if (lit) return 0.95f / (1 + 0.03f * z * z);
    float l = 1.1f / (1 + 0.1f * z + 0.3f * z * z);
    return l > 0.9f ? 0.9f : l;
}
static float fracf(float x) { return x - floorf(x); }

/* ---- textures: return luminance 0..1 and set material ---- */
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
            lum = 0.42f + 0.2f * (fbm(u * 12, v * 12, 3) - 0.5f);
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
        int side = 0; char t = T_WALL;
        for (int k = 0; k < 64; k++) {
            lastx = mx; lasty = my;
            if (sdx < sdy) { sdx += ddx; mx += stx; side = 0; } else { sdy += ddy; my += sty; side = 1; }
            t = game_tile(g, mx, my);
            if (game_blocks(t)) break;
        }
        float pd = side == 0 ? sdx - ddx : sdy - ddy;
        if (pd < 0.05f) pd = 0.05f;
        float hx = camx + pd * rdx, hy = camy + pd * rdy;
        float u = fracf(side == 0 ? hy : hx);
        if ((side == 0 && rdx > 0) || (side == 1 && rdy < 0)) u = 1 - u;
        float top = cy - f * 0.5f / pd, bot = cy + f * 0.5f / pd;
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
                if (isf) l = floor_tex(wx, wy, game_tile(g, cxl, cyl), &m, &o);
                else l = ceil_tex(wx, wy, &m);
                G_lum[y][x] = l * light_at(g, cxl, cyl, z); G_mat[y][x] = m; G_z[y][x] = z; G_oid[y][x] = o;
            }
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
    for (int k = 0; k < n; k++) {
        const Thing *e = &th[order[k]];
        float rx = e->x + 0.5f - camx, ry = e->y + 0.5f - camy;
        float z = dist[k], xx = rx * rgx + ry * rgy;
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
            fb[VIEW_Y + y][x] = ink ? PAL_INK : pal_ramp(G_mat[y][x], q);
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
