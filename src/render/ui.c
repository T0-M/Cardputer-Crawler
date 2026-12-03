/* render/ui.c - text UI, alerts, parchment minimap and full map, and render_frame(). */
#include "render.h"
#include "view3d.h"
#include "palette.h"
#include "noise.h"
#include "font5x8.h"
#include "font6x10.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <stdlib.h>

static uint32_t PAL[256];
static uint8_t PARCH[SCR_H][SCR_W];   /* dithered parchment texture, built once */

const uint32_t *render_palette(void) { return PAL; }

void render_init(void) {
    palette_build(PAL);
    float err[2][SCR_W + 2] = {{0}};
    for (int y = 0; y < SCR_H; y++) {
        float *cur = err[y & 1], *nxt = err[(y + 1) & 1];
        memset(nxt, 0, sizeof(float) * (SCR_W + 2));
        for (int x = 0; x < SCR_W; x++) {
            float l = 0.66f + 0.22f * (fbm(x * 0.05f, y * 0.05f, 4) - 0.5f) + 0.08f * (hash3(x, y, 3) - 0.5f);
            float v = l * 4 + cur[x + 1];
            int q = (int)lrintf(v); if (q < 1) q = 1; if (q > 4) q = 4;
            float e = v - q;
            cur[x + 2] += e * 7 / 16; nxt[x] += e * 3 / 16; nxt[x + 1] += e * 5 / 16; nxt[x + 2] += e / 16;
            PARCH[y][x] = (uint8_t)(PAL_PARCH0 + q);
        }
    }
}

static void put(uint8_t fb[SCR_H][SCR_W], int x, int y, uint8_t c) {
    if (x >= 0 && y >= 0 && x < SCR_W && y < SCR_H) fb[y][x] = c;
}
static void rect(uint8_t fb[SCR_H][SCR_W], int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) put(fb, x, y, c);
}
static void line(uint8_t fb[SCR_H][SCR_W], int x0, int y0, int x1, int y1, uint8_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        put(fb, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void tri(uint8_t fb[SCR_H][SCR_W], float ax, float ay, float bx, float by, float cx, float cy, uint8_t c) {
    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        float px = x + 0.5f, py = y + 0.5f;
        float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
        float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
        float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
        int neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
        if (!(neg && pos)) put(fb, x, y, c);
    }
}
static int text(uint8_t fb[SCR_H][SCR_W], int x, int y, const char *s, uint8_t c) {
    for (; *s; s++, x += 5) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) continue;
        for (int r = 0; r < 8; r++) for (int b = 0; b < 5; b++)
            if (FONT5X8[ch - 32][r] >> (4 - b) & 1) put(fb, x + b, y + r, c);
    }
    return x;
}

/* the larger 6x10 font, for the message line, prompts and menus */
static int text_big(uint8_t fb[SCR_H][SCR_W], int x, int y, const char *s, uint8_t c) {
    for (; *s; s++, x += 6) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) continue;
        for (int r = 0; r < 10; r++) for (int b = 0; b < 6; b++)
            if (FONT6X10[ch - 32][r] >> (5 - b) & 1) put(fb, x + b, y + r, c);
    }
    return x;
}
/* large if it fits in maxw pixels, else the small font (one row lower, to sit on the same line) */
static int text_fit(uint8_t fb[SCR_H][SCR_W], int x, int y, int maxw, const char *s, uint8_t c) {
    if ((int)strlen(s) * 6 <= maxw) return text_big(fb, x, y, s, c);
    return text(fb, x, y + 1, s, c);
}

static const char FACE_CH[4] = { 'N', 'E', 'S', 'W' };

/* arrow pointing in a map direction, inside a cell of size cw x ch at (x,y) */
static void map_arrow(uint8_t fb[SCR_H][SCR_W], int x, int y, int cw, int ch, int facing) {
    float l = x + 1, r = x + cw - 1, t = y + 1, b = y + ch - 1, mx = x + cw / 2.0f, my = y + ch / 2.0f;
    switch (facing) {
    case DIR_N: tri(fb, mx, t, l, b, r, b, PAL_REDINK); break;
    case DIR_S: tri(fb, mx, b, l, t, r, t, PAL_REDINK); break;
    case DIR_E: tri(fb, r, my, l, t, l, b, PAL_REDINK); break;
    default:    tri(fb, l, my, r, t, r, b, PAL_REDINK); break;
    }
}

/* draws the remembered map in parchment-and-ink style. Cell (mx,my) goes to
   (ox + (mx-mx0)*cw, oy + (my-my0)*ch); only cells inside the clip box are drawn. */
static int wallish(char t) { return game_blocks(t) && t != T_DOOR_C; }
static void draw_map(const Game *g, uint8_t fb[SCR_H][SCR_W], int ox, int oy, int cw, int ch,
                     int mx0, int my0, int ncols, int nrows, int cx0, int cy0, int cx1, int cy1) {
    for (int pass = 0; pass < 3; pass++)
    for (int j = 0; j < nrows; j++) for (int i = 0; i < ncols; i++) {
        int mx = mx0 + i, my = my0 + j;
        if (mx < 0 || my < 0 || mx >= MAP_W || my >= MAP_H || !g->seen[my][mx]) continue;
        int x = ox + i * cw, y = oy + j * ch;
        if (x < cx0 || y < cy0 || x + cw > cx1 || y + ch > cy1) continue;
        char t = g->tile[my][mx];
        if (pass == 0) {
            if (wallish(t)) {
                int nb = 0;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
                    if (!wallish(game_tile(g, mx + dx, my + dy))) nb = 1;
                if (nb) for (int k = 0; k < cw + ch; k += 3) {
                    int ax = x + (k < ch ? 0 : k - ch), ay = y + (k < ch ? k : ch - 1);
                    int bx = x + (k < cw ? k : cw - 1), by = y + (k < cw ? 0 : k - cw);
                    line(fb, ax, ay, bx, by, PAL_PARCH0 + 0);
                }
            } else if (t == T_ROAD) rect(fb, x, y, x + cw - 1, y + ch - 1, PAL_PARCH0 + 2);
            else if (t == T_GRASS || t == T_BRUSH || t == T_TREE) rect(fb, x, y, x + cw - 1, y + ch - 1, PAL_PARCH0 + 3);
            else rect(fb, x, y, x + cw - 1, y + ch - 1, PAL_PARCH0 + 4);
        } else if (pass == 1 && !wallish(t)) {
            if (wallish(game_tile(g, mx, my - 1))) line(fb, x, y, x + cw - 1, y, PAL_MAPINK);
            if (wallish(game_tile(g, mx, my + 1))) line(fb, x, y + ch - 1, x + cw - 1, y + ch - 1, PAL_MAPINK);
            if (wallish(game_tile(g, mx - 1, my))) line(fb, x, y, x, y + ch - 1, PAL_MAPINK);
            if (wallish(game_tile(g, mx + 1, my))) line(fb, x + cw - 1, y, x + cw - 1, y + ch - 1, PAL_MAPINK);
            if (t == T_DOOR_C) rect(fb, x + 1, y + 1, x + cw - 2, y + ch - 2, PAL_DOOR);
            if (t == T_DOOR_O) { rect(fb, x, y, x + 1, y + ch - 1, PAL_DOOR); }
            if (t == T_DOWN || t == T_UP) {     /* an inked arrow filling the square: which way the stairs go */
                static const uint8_t ARW[8] = { 0x18, 0x3c, 0x7e, 0xff, 0x18, 0x18, 0x18, 0x18 };   /* up; bit 7 = left */
                for (int yy = 0; yy < ch; yy++) for (int xx = 0; xx < cw; xx++) {
                    int r = yy * 8 / ch, b = xx * 8 / cw;
                    if (ARW[r] >> (7 - b) & 1) put(fb, x + xx, t == T_DOWN ? y + ch - 1 - yy : y + yy, PAL_MAPINK);   /* short cells lose shaft, not tip */
                }
            }
            if (t == T_TREE && game_tree_kind(mx, my) == TREE_PINE) {   /* a little fir */
                int c = x + cw / 2, h = ch - 2;
                for (int r = 0; r < h; r++) { int w = r * (cw - 1) / (2 * h); line(fb, c - w, y + 1 + r, c + w, y + 1 + r, r == h - 1 || w == 0 ? PAL_MAPINK : PAL_PARCH0 + 1); put(fb, c - w, y + 1 + r, PAL_MAPINK); put(fb, c + w, y + 1 + r, PAL_MAPINK); }
            } else if (t == T_TREE) {            /* a little round crown on a stalk */
                int c = x + cw / 2, r = cw / 2 - 1 < 1 ? 1 : cw / 2 - 1;
                for (int yy = -r; yy <= r; yy++) for (int xx = -r; xx <= r; xx++)
                    if (xx * xx + yy * yy <= r * r) put(fb, c + xx, y + 1 + r + yy, (xx * xx + yy * yy >= (r - 1) * (r - 1)) ? PAL_MAPINK : PAL_PARCH0 + 1);
                line(fb, c, y + 2 * r + 1, c, y + ch - 1, PAL_MAPINK);
            }
            if (t == T_GATE) {                   /* a small blue ring */
                int c = x + cw / 2, cyy = y + ch / 2, r = (cw < ch ? cw : ch) / 2 - 1;
                for (int yy = -r; yy <= r; yy++) for (int xx = -r; xx <= r; xx++) {
                    int d = xx * xx + yy * yy;
                    if (d <= r * r && d >= (r - 1) * (r - 1)) put(fb, c + xx, cyy + yy, PAL_BLUEINK);
                }
            }
            if (t == T_BRUSH) { put(fb, x + 1, y + ch - 2, PAL_MAPINK); put(fb, x + cw / 2, y + ch / 2, PAL_MAPINK); put(fb, x + cw - 2, y + 1, PAL_MAPINK); }
            if (t == T_WATER)
                for (int yy = y + 1; yy < y + ch; yy += 3) for (int xx = x; xx < x + cw; xx++)
                    put(fb, xx, yy + ((xx >> 1) & 1), PAL_BLUEINK);
        } else if (pass == 2) {
            Thing e;
            int dist = abs(mx - g->px) + abs(my - g->py);
            if (game_thing_at(g, mx, my, &e) && (!e.is_monster || dist <= 6)) {
                char s[2] = { e.glyph, 0 };
                text(fb, x + (cw - 5) / 2, y + (ch - 8) / 2, s, e.is_monster ? PAL_REDINK : PAL_BLUEINK);
            }
            if (mx == g->px && my == g->py) map_arrow(fb, x, y, cw, ch, g->facing);
        }
    }
}

/* the conversation panel: who, what they said (new topics in gold), then what you can say */
static void draw_talk(const Game *g, uint8_t fb[SCR_H][SCR_W]) {
    const int y0 = 72;
    rect(fb, 0, 0, SCR_W - 1, 9, PAL_INK);
    text(fb, 2, 1, npc_name(g), PAL_GOLD);
    rect(fb, 0, y0, SCR_W - 1, SCR_H - 1, PAL_INK);
    for (int x = 0; x < SCR_W; x++) put(fb, x, y0, PAL_DIM);
    /* word-wrap the reply at 62 columns; braces switch to gold and are not shown */
    const char *p = g->talk_reply; int line = 0, gold = 0;
    while (*p && line < 4) {
        int col = 0, last_sp = -1; const char *q = p, *brk = NULL;
        while (*q && col < 62) { if (*q == ' ') { last_sp = col; brk = q; } if (*q != '{' && *q != '}') col++; q++; }
        const char *end = (*q && brk && last_sp > 0) ? brk : q;
        int x = 4;
        for (const char *c = p; c < end; c++) {
            if (*c == '{') { gold = 1; continue; }
            if (*c == '}') { gold = 0; continue; }
            char s1[2] = { *c, 0 }; x = text(fb, x, y0 + 3 + line * 9, s1, gold ? PAL_GOLD : PAL_TXT);
        }
        p = end; while (*p == ' ') p++;
        line++;
    }
    /* your choices, six at a time around the pointer */
    const int oy = y0 + 41;
    for (int x = 0; x < SCR_W; x += 2) put(fb, x, oy - 3, PAL_DIM);
    const char *opt[12]; uint8_t fresh[12]; int n = npc_options(g, opt, fresh, 12);
    int sel = g->talk_sel < n ? g->talk_sel : 0, first = sel > 5 ? sel - 5 : 0;
    for (int i = first; i < n && i < first + 6; i++) {
        int y = oy + (i - first) * 9;
        char buf[72]; snprintf(buf, sizeof buf, "%d %s", i + 1, opt[i]);
        if (i == sel) { rect(fb, 0, y - 1, SCR_W - 1, y + 7, PAL_DIM); text(fb, 2, y, ">", PAL_WHITE); }
        text(fb, 10, y, buf, i == sel ? PAL_WHITE : fresh[i] ? PAL_GOLD : PAL_TXT);
    }
    if (n > 6) text(fb, SCR_W - 30, oy, first > 0 ? "more^" : "", PAL_DIM);
}

static void draw_alerts(const Game *g, uint8_t fb[SCR_H][SCR_W], int vw) {
    int y = VIEW_Y + VIEW_H / 2;
    char s[2] = { 0, 0 };
    if (g->alert_r) {
        int x = vw - 1;
        tri(fb, x + 1, y, x - 9, y - 8, x - 9, y + 8, PAL_RED);
        rect(fb, x - 20, y - 5, x - 11, y + 5, PAL_INK); s[0] = g->alert_r; text(fb, x - 18, y - 4, s, PAL_RED);
    }
    if (g->alert_l) {
        tri(fb, 0, y, 10, y - 8, 10, y + 8, PAL_RED);
        rect(fb, 11, y - 5, 20, y + 5, PAL_INK); s[0] = g->alert_l; text(fb, 13, y - 4, s, PAL_RED);
    }
    /* compass / behind strip */
    rect(fb, 0, 142, SCR_W - 1, 149, PAL_INK);
    for (int x = 0; x < SCR_W; x += 2) put(fb, x, 146, PAL_DIM);
    rect(fb, 0, 142, 9, 149, PAL_INK);
    s[0] = FACE_CH[g->facing]; text(fb, 2, 142, s, PAL_GOLD);
    if (g->alert_b) {
        int c = vw / 2;
        rect(fb, c - 17, 142, c + 17, 149, PAL_INK);
        tri(fb, c - 15, 143, c - 7, 143, c - 11, 148, PAL_RED);
        tri(fb, c + 7, 143, c + 15, 143, c + 11, 148, PAL_RED);
        s[0] = g->alert_b; text(fb, c - 2, 142, s, PAL_RED);
    }
}

static int text2(uint8_t fb[SCR_H][SCR_W], int x, int y, const char *s, uint8_t c) {   /* double size */
    for (; *s; s++, x += 12) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) continue;
        for (int r = 0; r < 8; r++) for (int b = 0; b < 5; b++)
            if (FONT5X8[ch - 32][r] >> (4 - b) & 1) rect(fb, x + b * 2, y + r * 2, x + b * 2 + 1, y + r * 2 + 1, c);
    }
    return x;
}

static void tombstone(const Game *g, uint8_t fb[SCR_H][SCR_W]) {
    /* dithered stone slab with a rounded top, a smooth pale face for the inscription */
    const int cx = 160, top = 14, w = 74, bot = 128;
    const float ah = w * 0.7f;                         /* height of the rounded top */
    float err[2][SCR_W + 2] = {{0}};
    for (int y = top; y <= bot + 6; y++) {
        float *cur = err[y & 1], *nxt = err[(y + 1) & 1];
        memset(nxt, 0, sizeof(float) * (SCR_W + 2));
        for (int x = cx - w - 14; x <= cx + w + 14; x++) {
            int in = 0, face = 0, grass = y > bot;
            float dx = (float)(x - cx) / w, dy = (float)(y - (top + ah)) / ah;
            if (y >= top + ah) in = abs(x - cx) <= w && y <= bot;
            else in = dx * dx + dy * dy <= 1;
            /* the face: the same outline, 10 pixels in */
            float fw = w - 10, fdx = (float)(x - cx) / fw, fdy = (float)(y - (top + ah)) / (ah - 10);
            if (!grass && y < bot - 4) face = y >= top + ah ? abs(x - cx) <= fw : fdx * fdx + fdy * fdy <= 1;
            if (!in && !grass) continue;
            if (face) { fb[y][x] = PAL_PARCH0 + 4; continue; }   /* flat colour: no dither behind letters */
            float l = grass ? 0.45f + 0.3f * (hash3(x, y, 4) - 0.5f)
                            : 0.36f + 0.3f * (fbm(x * 0.08f, y * 0.08f, 4) - 0.5f) - 0.3f * fmaxf(0, dx) * fmaxf(0, dx) + 0.1f * fmaxf(0, -dx);
            float v = l * 4 + cur[x + 1];
            int q = (int)lrintf(v); if (q < 0) q = 0; if (q > 4) q = 4;
            float e = v - q;
            cur[x + 2] += e * 7 / 16; nxt[x] += e * 3 / 16; nxt[x + 1] += e * 5 / 16; nxt[x + 2] += e / 16;
            fb[y][x] = grass ? pal_ramp(M_LETTER0 + CLR_GREEN, q) : (uint8_t)(PAL_PARCH0 + (q > 2 ? 2 : q));
        }
    }
    /* chiselled edge round the face (from a copy, so the edge doesn't spread) */
    static uint8_t face[SCR_H][SCR_W];
    for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) face[y][x] = fb[y][x] == PAL_PARCH0 + 4;
    for (int y = top + 1; y < bot; y++) for (int x = cx - w; x <= cx + w; x++)
        if (face[y][x] && (!face[y - 1][x] || !face[y][x - 1] || !face[y][x + 1] || !face[y + 1][x])) fb[y][x] = PAL_INK;
    char buf[160]; const char *lines[6]; char l3[24], l5[32];
    snprintf(l3, sizeof l3, "%d gold", g->gold);
    snprintf(l5, sizeof l5, "Dlvl %d, turn %ld", g->dlvl, g->turn);
    const char *by = g->killer;                    /* "killed by a jackal" -> two lines */
    char k1[64] = "", k2[64] = "";
    const char *sp = strstr(by, " by ");
    if (sp) { snprintf(k1, sizeof k1, "%.*s", (int)(sp - by + 3), by); snprintf(k2, sizeof k2, "%s", sp + 4); }
    else snprintf(k1, sizeof k1, "%s", by);
    text2(fb, cx - 29, top + 20, "R I P", PAL_INK);
    lines[0] = "the hero"; lines[1] = k1; lines[2] = k2; lines[3] = l3; lines[4] = l5;
    int n = 5, y = top + 44;
    for (int i = 0; i < n; i++) {
        if (!lines[i][0]) continue;
        text(fb, cx - (int)strlen(lines[i]) * 5 / 2, y, lines[i], i == 0 ? PAL_INK : PAL_MAPINK);
        y += i == 0 || i == 2 ? 13 : 10;   /* a gap after the name and after the cause */
    }
    text(fb, 2, 1, "You die...", PAL_TXT);
    snprintf(buf, sizeof buf, "%s on dungeon level %d, turn %ld.", g->killer, g->dlvl, g->turn);
    buf[0] = (char)(buf[0] - 32 * (buf[0] >= 'a' && buf[0] <= 'z'));
    text(fb, 2, 141, buf, PAL_DIM);
    snprintf(buf, sizeof buf, "Reached experience level %d with %d experience points.", g->xl, g->exp);
    text(fb, 2, 151, buf, PAL_DIM);
    text(fb, 2, 161, "Any key: new game     S: quit", PAL_GOLD);
}

/* item menus: a plain dark panel over the view (no texture, for legibility on the LCD),
   NetHack-style "a - item" lines, 13 per page */
static void draw_menu(const Game *g, uint8_t fb[SCR_H][SCR_W]) {
    const int x0 = 0, y0 = VIEW_Y, x1 = SCR_W - 1, y1 = VIEW_Y + VIEW_H - 1;
    rect(fb, x0, y0, x1, y1, PAL_INK);
    for (int x = x0; x <= x1; x++) { fb[y0][x] = PAL_DIM; fb[y1][x] = PAL_DIM; }
    for (int y = y0; y <= y1; y++) { fb[y][x0] = PAL_DIM; fb[y][x1] = PAL_DIM; }
    text_fit(fb, x0 + 5, y0 + 2, x1 - x0 - 10, g->menu_title, PAL_GOLD);
    for (int x = x0 + 4; x <= x1 - 4; x += 2) put(fb, x, y0 + 12, PAL_DIM);
    const int per = MENU_PER, pages = (g->menu_n + per - 1) / per;
    int first = g->menu_page * per;
    for (int i = first; i < g->menu_n && i < first + per; i++) {
        int y = y0 + 14 + (i - first) * 10;
        char line[MSG_LEN + 8];
        if (g->menu_key[i]) {
            snprintf(line, sizeof line, "%c - %s", g->menu_key[i], g->menu_line[i]);
            text_fit(fb, x0 + 5, y, x1 - x0 - 8, line, PAL_WHITE);
        } else text_fit(fb, x0 + 3, y, x1 - x0 - 6, g->menu_line[i], g->menu_line[i][0] == ' ' ? PAL_WHITE : PAL_GOLD);   /* heading, or an indented line */
    }
    char foot[64];
    if (pages > 1) snprintf(foot, sizeof foot, "(%d of %d)  space: more  Esc: close", g->menu_page + 1, pages);
    else snprintf(foot, sizeof foot, g->menu_kind == MENU_LIST ? "Esc: close" : "letter: choose  Esc: close");
    text(fb, x1 - 4 - (int)strlen(foot) * 5, y1 - 9, foot, PAL_DIM);
}

void render_frame(const Game *g, uint8_t fb[SCR_H][SCR_W]) {
    memset(fb, PAL_INK, SCR_W * SCR_H);
    char buf[128];
    if (g->state == STATE_DEAD && g->msg_cur >= 0) {
        char page[128]; int more = game_msg_page(g, page, sizeof page);
        if (!more) { tombstone(g, fb); return; }
    }
    if (g->show_history) {
        text(fb, 2, 1, "Message history", PAL_GOLD);
        for (int x = 0; x < SCR_W; x += 2) put(fb, x, 11, PAL_DIM);
        for (int i = 0; i < g->n_hist; i++) text(fb, 2, 14 + i * 9, g->hist[i], i == g->n_hist - 1 ? PAL_WHITE : PAL_TXT);
        text(fb, 2, 161, "Any key: close", PAL_DIM);
        return;
    }
    if (g->show_fullmap) {
        memcpy(fb, PARCH, sizeof PARCH);
        for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) {   /* darkened edges */
            int e = x < y ? x : y; int e2 = SCR_W - 1 - x < SCR_H - 1 - y ? SCR_W - 1 - x : SCR_H - 1 - y;
            if (e2 < e) e = e2;
            if (e < 4 && hash3(x, y, 9) < (4 - e) / 4.0f) fb[y][x] = PAL_PARCH0;
        }
        if (game_place(g)) snprintf(buf, sizeof buf, "%s", game_place(g));
        else snprintf(buf, sizeof buf, "Dlvl %d", g->dlvl);
        text(fb, 6, 3, buf, PAL_MAPINK);
        text(fb, SCR_W - 12, 3, "N", PAL_REDINK);
        draw_map(g, fb, (SCR_W - MAP_W * (288 / MAP_W)) / 2, 14, 288 / MAP_W, 7, 0, 0, MAP_W, MAP_H, 0, 0, SCR_W, 160);
        rect(fb, 0, 160, SCR_W - 1, SCR_H - 1, PAL_INK);
        text(fb, 2, 161, "Any key: close map", PAL_TXT);
        return;
    }
    int vw = g->show_minimap ? 232 : SCR_W;
    static int cur_theme = 0;
    int th = view3d_theme(g);
    if (th != cur_theme) { palette_theme(PAL, th); cur_theme = th; }
    view3d_draw(g, fb, vw);
    if (g->show_minimap) {
        for (int y = VIEW_Y; y < VIEW_Y + VIEW_H; y++) for (int x = vw; x < SCR_W; x++) fb[y][x] = PARCH[y][x];
        for (int y = VIEW_Y; y < VIEW_Y + VIEW_H; y++) { fb[y][vw] = PAL_INK; fb[y][vw + 1] = PAL_INK; }
        text(fb, vw + 42, VIEW_Y + 2, "N", PAL_REDINK);
        const int cw = 8, ch = 8, cols = 10, rows = 14;
        draw_map(g, fb, vw + 4, VIEW_Y + 12, cw, ch, g->px - cols / 2, g->py - rows / 2 - 1, cols, rows,
                 vw + 2, VIEW_Y + 11, SCR_W - 1, VIEW_Y + VIEW_H - 1);
    }
    draw_alerts(g, fb, vw);
    rect(fb, 0, 0, SCR_W - 1, 9, PAL_INK);
    if (g->ui_mode == UI_MENU) draw_menu(g, fb);
    if (g->ui_mode == UI_TALK) { draw_talk(g, fb); return; }
    char page[128]; game_msg_page(g, page, sizeof page);
    text_fit(fb, 2, 0, SCR_W - 2, page, PAL_TXT);
    if (g->ui_mode == UI_PROMPT) {          /* the question sits on its own strip under the messages */
        rect(fb, 0, 10, SCR_W - 1, 20, PAL_INK);
        text_fit(fb, 2, 10, SCR_W - 2, g->ui_prompt, PAL_GOLD);
    }
    rect(fb, 0, 150, SCR_W - 1, SCR_H - 1, PAL_INK);
    /* HP turns gold below 2/3 and red below 1/3 */
    uint8_t hpc = g->hp * 3 <= g->hpmax ? PAL_RED : g->hp * 3 <= g->hpmax * 2 ? PAL_GOLD : PAL_TXT;
    snprintf(buf, sizeof buf, "HP:%d(%d)", g->hp < 0 ? 0 : g->hp, g->hpmax);
    int x = text(fb, 2, 151, buf, hpc);
    snprintf(buf, sizeof buf, " Pw:%d(%d) AC:%d XL:%d $:%d T:%ld", g->pw, g->pwmax, g->ac, g->xl, g->gold, g->turn);
    text(fb, x, 151, buf, PAL_TXT);
    if (game_place(g)) snprintf(buf, sizeof buf, "%s  Exp:%d/%ld", game_place(g), g->exp, newuexp(g->xl));
    else snprintf(buf, sizeof buf, "Dlvl:%d  Exp:%d/%ld", g->dlvl, g->exp, newuexp(g->xl));
    x = text(fb, 2, 161, buf, PAL_TXT);
    /* conditions, NetHack-style, on the right of the second line */
    const char *cond[5]; uint8_t cc[5]; int nc = 0;
    if (UHS_NAME[g->uhs][0]) { cond[nc] = UHS_NAME[g->uhs]; cc[nc++] = g->uhs >= UHS_WEAK ? PAL_RED : PAL_GOLD; }
    if (g->sick) { cond[nc] = "FoodPois"; cc[nc++] = PAL_RED; }
    if (g->confused) { cond[nc] = "Conf"; cc[nc++] = PAL_GOLD; }
    int enc = encumbrance(g);
    if (enc) { cond[nc] = ENC_NAME[enc]; cc[nc++] = enc >= 3 ? PAL_RED : PAL_GOLD; }
    if (nc == 0) text(fb, x + 10, 161, "i:inv h:log Tab:map", PAL_DIM);
    for (int i = 0; i < nc; i++) { x = text(fb, x + 5, 161, cond[i], cc[i]); }
}
