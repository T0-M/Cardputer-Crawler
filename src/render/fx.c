/* render/fx.c - short hit animations drawn over a finished frame.
   When you hit a monster a blood slash cuts across it and drips; when you are hit
   a blood splotch lands on the view and darkens away. Each effect is FX_STEPS
   frames; the slash plays first, then the splotch. */
#include "render.h"
#include "view3d.h"
#include "palette.h"
#include "noise.h"
#include <math.h>

#define FX_STEPS 4

#define BURST_STEPS 3

static int fly_steps(const Game *g) {
    if (!g->fx_fly) return 0;
    int n = g->fx_fly + 1;
    return n < 2 ? 2 : n > 6 ? 6 : n;
}
int render_fx_frames(const Game *g) {
    if (g->show_fullmap || g->show_history || g->ui_mode == UI_MENU) return 0;
    return fly_steps(g) + (g->fx_fly && g->fx_fpot ? BURST_STEPS : 0)
         + (g->fx_hit ? FX_STEPS : 0) + (g->fx_hurt ? FX_STEPS : 0);
}
int render_fx_phase(const Game *g, int frame) {
    int n = fly_steps(g);
    if (frame < n) return FXP_FLY;
    frame -= n;
    n = g->fx_fly && g->fx_fpot ? BURST_STEPS : 0;
    if (frame < n) return FXP_BURST;
    frame -= n;
    if (g->fx_hit && frame < FX_STEPS) return FXP_SLASH;
    return FXP_HURT;
}

typedef struct { uint8_t (*fb)[SCR_W]; int vw; } Clip;
static void px(Clip *c, int x, int y, uint8_t col) {
    if (x >= 0 && x < c->vw && y >= VIEW_Y && y < VIEW_Y + VIEW_H) c->fb[y][x] = col;
}

/* distance from p to segment a-b, and how far along it (0..1) */
static float seg_dist(float pxv, float pyv, float ax, float ay, float bx, float by, float *s) {
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 0 ? ((pxv - ax) * dx + (pyv - ay) * dy) / l2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    *s = t;
    float ex = ax + t * dx - pxv, ey = ay + t * dy - pyv;
    return sqrtf(ex * ex + ey * ey);
}

static void slash(const Game *g, Clip *c, int step) {
    float x0, y0, w, h;
    if (!view3d_project(g, c->vw, g->fx_hx, g->fx_hy, 0.78f, &x0, &y0, &w, &h)) return;
    y0 += VIEW_Y;
    /* top right to bottom left, a little wider than the letter */
    float ax = x0 + w * 1.05f, ay = y0 + h * 0.08f, bx = x0 - w * 0.05f, by = y0 + h * 0.92f;
    float reach = step == 0 ? 0.55f : 1.0f;          /* the cut sweeps in on the first frame */
    float thick = h / 14; if (thick < 2.5f) thick = 2.5f;
    int bx0 = (int)fminf(ax, bx) - (int)thick - 2, bx1 = (int)fmaxf(ax, bx) + (int)thick + 2;
    int by0 = (int)ay - (int)thick - 2, by1 = (int)by + (int)thick + 2;
    for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) {
        float s, d = seg_dist(x + 0.5f, y + 0.5f, ax, ay, bx, by, &s);
        if (s > reach) continue;
        float tw = thick * sinf(3.14159f * (s / reach * 0.9f + 0.05f));   /* tapered ends */
        if (d < tw * 0.5f) px(c, x, y, PAL_RED);
        else if (d < tw) px(c, x, y, PAL_REDINK);
        else if (d < tw + 1) px(c, x, y, PAL_INK);
    }
    if (step < 2) return;
    /* drips run down from the cut */
    int nd = 3 + (int)(h / 25);
    for (int i = 0; i < nd; i++) {
        float s = 0.15f + 0.7f * (i + hash3(i, g->fx_hx, g->fx_hy) * 0.8f) / nd;
        float sx = ax + (bx - ax) * s, sy = ay + (by - ay) * s + thick * 0.3f;
        float len = h * (step == 2 ? 0.08f : 0.18f) * (0.5f + hash3(i, 7, (int)g->turn));
        int dw = thick > 4 ? 2 : 1;
        for (int k = 0; k < (int)len; k++)
            for (int j = 0; j < dw; j++) px(c, (int)sx + j, (int)sy + k, PAL_REDINK);
        for (int j = -1; j <= dw; j++) px(c, (int)sx + j - (j > 0), (int)(sy + len), PAL_RED);   /* the bead */
    }
}

static void splotch(const Game *g, Clip *c, int step) {
    int n = g->fx_hurt > 3 ? 3 : g->fx_hurt;
    int vh = VIEW_H, vw = c->vw;
    for (int b = 0; b < n; b++) {
        int seed = (int)g->turn * 3 + b;
        float cxp = vw * (0.25f + 0.5f * hash3(seed, 1, 11)), cyp = VIEW_Y + vh * (0.3f + 0.4f * hash3(seed, 2, 11));
        float R = vh * (0.13f + 0.06f * hash3(seed, 3, 11)) * (step == 0 ? 0.7f : 1.0f);
        int x0 = (int)(cxp - R * 2.4f), x1 = (int)(cxp + R * 2.4f);
        int y0 = (int)(cyp - R * 2.4f), y1 = (int)(cyp + R * 2.4f);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float dx = x + 0.5f - cxp, dy = y + 0.5f - cyp, d = sqrtf(dx * dx + dy * dy) / R;
            float a = atan2f(dy, dx);
            /* ragged rim, with a few spikes thrown outwards */
            float rim = 0.75f + 0.45f * vnoise(cosf(a) * 1.6f + seed * 5, sinf(a) * 1.6f + seed * 3)
                      + 0.12f * vnoise(cosf(a) * 5 + seed, sinf(a) * 5);
            int sb = (int)((a + 3.14159f) / 6.28318f * 14);
            float sp = hash3(sb, seed, 21);
            if (sp > 0.72f) {
                float mid = (sb + 0.5f) / 14 * 6.28318f - 3.14159f;
                float off = fabsf(a - mid) * 14 / 6.28318f;      /* 0 at the spike centre, 0.5 at its edge */
                float spike = (sp - 0.72f) * 2.2f * (1 - off * 2);
                if (spike > 0) rim += spike;
            }
            int in = d < rim;
            if (!in) {   /* droplets beyond the rim */
                for (int k = 0; k < 10 && !in; k++) {
                    float da = hash3(k, seed, 31) * 6.28318f, dr = R * (1.3f + 0.9f * hash3(k, seed, 32));
                    float rr = R * (0.08f + 0.1f * hash3(k, seed, 33));
                    float ex = x + 0.5f - (cxp + cosf(da) * dr), ey = y + 0.5f - (cyp + sinf(da) * dr);
                    if (ex * ex + ey * ey < rr * rr) in = 2;
                }
            }
            if (!in) continue;
            uint8_t col = (in == 1 && d < rim - 0.25f) ? PAL_RED : PAL_REDINK;
            if (step >= 2) col = PAL_REDINK;                          /* drying */
            if (step == 3 && ((x + y) & 1)) continue;                 /* and fading */
            if (in == 1 && d > rim - 0.08f) col = PAL_INK;            /* inked edge */
            px(c, x, y, col);
        }
    }
    if (step <= 1) {   /* a red flash round the edge of the view */
        for (int y = VIEW_Y; y < VIEW_Y + vh; y++) for (int x = 0; x < vw; x++) {
            int e = x < vw - 1 - x ? x : vw - 1 - x;
            int ey = y - VIEW_Y < VIEW_Y + vh - 1 - y ? y - VIEW_Y : VIEW_Y + vh - 1 - y;
            if (ey < e) e = ey;
            int band = step == 0 ? 6 : 3;
            if (e < band && hash3(x, y, 41) < (band - e) / (float)band) px(c, x, y, e < 2 ? PAL_RED : PAL_REDINK);
        }
    }
}

/* a point in the world (squares, height above the floor) on screen; 0 if behind you */
static int proj(const Game *g, int vw, float wx, float wy, float hh, float *sx, float *sy, float *sc) {
    const float f = vw >= 300 ? 125.0f : 105.0f;
    float fwx = DIR_DX[g->facing], fwy = DIR_DY[g->facing], rgx = -fwy, rgy = fwx;
    float camx = g->px + 0.5f - fwx * 0.35f, camy = g->py + 0.5f - fwy * 0.35f;
    float rx = wx - camx, ry = wy - camy, z = rx * fwx + ry * fwy, xx = rx * rgx + ry * rgy;
    if (z < 0.2f) return 0;
    *sx = vw / 2.0f + f * xx / z; *sy = VIEW_Y + VIEW_H / 2.0f + f * (0.5f - hh) / z; *sc = f / z;
    return 1;
}
/* where the thrown thing is at t (0 in your hand .. 1 where it stops) */
static int fly_pos(const Game *g, int vw, float t, float *sx, float *sy, float *sc) {
    float dx = DIR_DX[g->fx_fdir], dy = DIR_DY[g->fx_fdir];
    float ax = g->px + 0.5f + dx * 0.3f + DIR_DX[(g->facing + 1) & 3] * 0.22f;   /* low, in the right hand */
    float ay = g->py + 0.5f + dy * 0.3f + DIR_DY[(g->facing + 1) & 3] * 0.22f;
    float bx = g->fx_tx + 0.5f + dx * (g->fx_fend == 2 ? 0.45f : 0), by = g->fx_ty + 0.5f + dy * (g->fx_fend == 2 ? 0.45f : 0);
    float hh = g->fx_fend == 0 ? 0.28f + 0.35f * t - 0.6f * t * t : 0.28f + 0.12f * t;   /* a lob, or straight in */
    if (hh < 0.04f) hh = 0.04f;
    return proj(g, vw, ax + (bx - ax) * t, ay + (by - ay) * t, hh, sx, sy, sc);
}
static void disc(Clip *c, float cx, float cy, float r, uint8_t fill, uint8_t edge) {
    for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
        float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
        if (d < r - 0.8f) px(c, x, y, fill); else if (d < r + 0.4f) px(c, x, y, edge);
    }
}
static void flying(const Game *g, Clip *c, int step) {
    int n = fly_steps(g);
    float t = (step + 0.6f) / n, sx, sy, sc;
    if (!fly_pos(g, c->vw, t, &sx, &sy, &sc)) return;
    int mat = M_LETTER0 + g->fx_fclr;
    float r = sc * 0.06f; if (r < 1.5f) r = 1.5f;
    if (g->fx_fpot) {                                   /* a round flask with a neck */
        disc(c, sx, sy, r, pal_ramp(mat, 3), PAL_INK);
        px(c, (int)(sx - r * 0.35f), (int)(sy - r * 0.35f), PAL_WHITE);   /* glint */
        for (int k = 1; k <= (int)(r * 0.8f) + 1; k++) {
            px(c, (int)sx, (int)(sy - r - k + 1), PAL_INK); px(c, (int)sx + 1, (int)(sy - r - k + 1), PAL_INK);
        }
    } else if (g->fx_fwep) {                            /* a blade, spinning end over end */
        float a = step * 1.9f + 0.6f, L = r * 2.4f, ca = cosf(a) * L, sa = sinf(a) * L;
        for (int k = -10; k <= 10; k++) {
            float u = k / 10.0f; int x = (int)(sx + ca * u), y = (int)(sy + sa * u);
            px(c, x, y, u > -0.35f ? PAL_WHITE : pal_ramp(M_WOOD, 2));
            px(c, x + 1, y, u > -0.35f ? pal_ramp(M_IRON, 3) : PAL_INK);
        }
    } else disc(c, sx, sy, r, pal_ramp(mat, 2), PAL_INK);
}
/* the flask breaks where it stopped: a splash of its colour and flying glass */
static void burst(const Game *g, Clip *c, int step) {
    float sx, sy, sc;
    if (!fly_pos(g, c->vw, 1.0f, &sx, &sy, &sc)) return;
    int mat = M_LETTER0 + g->fx_fclr;
    float R = sc * (0.12f + 0.12f * step), Rmin = 5.0f + 5.0f * step;
    if (R < Rmin) R = Rmin;
    for (int k = 0; k < 14; k++) {                      /* the splash: blobs thrown outwards */
        float a = hash3(k, g->fx_tx, g->fx_ty) * 6.28318f, d = R * (0.3f + 0.7f * hash3(k, 5, (int)g->turn));
        float rr = sc * 0.035f * (1.2f - step * 0.3f); if (rr < 1.6f) rr = 1.6f;
        float bx = sx + cosf(a) * d, by = sy + sinf(a) * d * 0.7f + step * sc * 0.03f;
        if (step == 2 && (k & 1)) continue;
        disc(c, bx, by, rr, pal_ramp(mat, step == 0 ? 4 : 3), pal_ramp(mat, 1));
    }
    for (int k = 0; k < 8; k++) {                       /* glints of glass */
        float a = hash3(k, 9, g->fx_ty) * 6.28318f, d = R * (0.6f + 0.6f * hash3(k, 3, g->fx_tx));
        px(c, (int)(sx + cosf(a) * d), (int)(sy + sinf(a) * d * 0.8f), PAL_WHITE);
    }
}

void render_fx(const Game *g, uint8_t fb[SCR_H][SCR_W], int frame) {
    Clip c = { fb, g->show_minimap ? 232 : SCR_W };
    int n = fly_steps(g);
    if (frame < n) { flying(g, &c, frame); return; }
    frame -= n;
    n = g->fx_fly && g->fx_fpot ? BURST_STEPS : 0;
    if (frame < n) { burst(g, &c, frame); return; }
    frame -= n;
    if (g->fx_hit) {
        if (frame < FX_STEPS) { slash(g, &c, frame); return; }
        frame -= FX_STEPS;
    }
    if (g->fx_hurt && frame < FX_STEPS) splotch(g, &c, frame);
}
