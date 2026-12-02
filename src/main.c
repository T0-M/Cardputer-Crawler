/* main.c - game loop. Options:
     --scale N        window scale (desktop) / max scale (device)
     --keys STR       feed these keys first; with --shot, runs headless.
                      Escapes: \t Tab, \e Esc, \n Enter, \U \D \L \R arrows, \\ backslash
     --shot FILE.ppm  write the frame after --keys to a PPM file and exit
     --bench N        render N frames and print the time per frame, then exit
     --seed N         RNG seed (default 1); seed + keys reproduce a game exactly
     --fx N           with --shot: draw frame N of the last input's hit animation
     --testmap        play the fixed test levels instead of generated ones (tests use this)
     --ascii / --tiles   draw creatures as letters / as tiles (default tiles). O switches in game;
                      the choice is kept in ~/.cardputer-crawler (not read with --shot or --bench) */
#define _POSIX_C_SOURCE 199309L
#include "core/game.h"
#include "render/render.h"
#include "platform/platform.h"
#include "keymap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint8_t FB[SCR_H][SCR_W], BASE[SCR_H][SCR_W];

#define FX_MS 55   /* per animation frame */

static int write_ppm(const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); return 1; }
    const uint32_t *pal = render_palette();
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) {
        uint32_t c = pal[FB[y][x]];
        fputc(c >> 16 & 255, f); fputc(c >> 8 & 255, f); fputc(c & 255, f);
    }
    return fclose(f) != 0;
}

/* the frame an animation frame is drawn over: a monster you killed stays in view
   while the slash plays, and falls once it is done */
#define FX_STEPS 4
static void fx_base(Game *g, int frame, uint8_t fb[SCR_H][SCR_W]) {
    Monster *m = g->fx_killed ? &g->mon[g->fx_killed - 1] : NULL;
    int show = m && !m->alive && g->fx_hit && frame < FX_STEPS && g->state == STATE_PLAY;
    if (show) m->alive = 1;
    render_frame(g, fb);
    if (show) m->alive = 0;
}

/* options that belong to the player, not the game: kept in ~/.cardputer-crawler */
static void options_path(char *buf, size_t n) {
    const char *h = getenv("HOME");
    snprintf(buf, n, "%s/.cardputer-crawler", h && *h ? h : ".");
}
static void options_load(void) {
    char p[512], line[128]; options_path(p, sizeof p);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "creatures=ascii", 15)) render_ascii_creatures = 1;
        else if (!strncmp(line, "creatures=tiles", 15)) render_ascii_creatures = 0;
    }
    fclose(f);
}
static void options_save(void) {
    char p[512]; options_path(p, sizeof p);
    FILE *f = fopen(p, "w"); if (!f) return;
    fprintf(f, "creatures=%s\n", render_ascii_creatures ? "ascii" : "tiles");
    fclose(f);
}

/* keys the front end handles itself; returns 1 if it took the key */
static int save_opts = 0;
static int front_key(Game *g, int k) {
    if (k == 'O' && g->state == STATE_PLAY && g->ui_mode == UI_NONE) {
        render_ascii_creatures = !render_ascii_creatures;
        pline(g, render_ascii_creatures ? "Creatures are shown as letters." : "Creatures are shown as tiles.");
        if (save_opts) options_save();
        return 1;
    }
    return 0;
}

static void feed(Game *g, const char *keys) {
    for (const char *p = keys; *p; p++) {
        int k = (unsigned char)*p;
        if (*p == '\\' && p[1]) {
            switch (p[1]) {
            case 't': k = KEY_TAB; break;   case 'e': k = KEY_ESC; break;  case 'n': k = KEY_ENTER; break;
            case 'U': k = KEY_UP; break;    case 'D': k = KEY_DOWN; break;
            case 'L': k = KEY_LEFT; break;  case 'R': k = KEY_RIGHT; break;
            case '\\': k = '\\'; break;
            }
            p++;
        }
        if (!front_key(g, k)) game_input(g, keymap_command(k), k < 256 ? k : 0);
    }
}

int main(int argc, char **argv) {
    int scale = 3, bench = 0, fx = -1, ascii = -1; unsigned long long seed = 1; const char *keys = NULL, *shot = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) keys = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--bench") && i + 1 < argc) bench = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--fx") && i + 1 < argc) fx = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--testmap")) game_test_map = 1;
        else if (!strcmp(argv[i], "--ascii")) ascii = 1;
        else if (!strcmp(argv[i], "--tiles")) ascii = 0;
        else { fprintf(stderr, "usage: %s [--scale N] [--keys STR] [--shot FILE.ppm] [--bench N] [--seed N] [--fx N] [--testmap] [--ascii|--tiles]\n", argv[0]); return 2; }
    }
    if (!shot && !bench) { options_load(); save_opts = 1; }
    if (ascii >= 0) render_ascii_creatures = ascii;
    static Game g;
    game_init(&g, seed);
    render_init();
    if (keys) feed(&g, keys);
    if (shot) {
        if (fx >= 0 && fx < render_fx_frames(&g)) fx_base(&g, fx, FB), render_fx(&g, FB, fx);
        else render_frame(&g, FB);
        return write_ppm(shot);
    }
    if (bench > 0) {
        struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
        for (int i = 0; i < bench; i++) { render_frame(&g, FB); g.facing = (g.facing + (i % 7 == 6)) & 3; }
        clock_gettime(CLOCK_MONOTONIC, &b);
        double ms = ((b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6) / bench;
        printf("%.2f ms per frame (%d frames)\n", ms, bench);
        return 0;
    }
    if (plat_init(SCR_W, SCR_H, scale) != 0) return 1;
    while (!g.quit) {
        render_frame(&g, FB);
        plat_present(&FB[0][0], render_palette(), SCR_W, SCR_H);
        int k = plat_getkey();
        if (k == KEY_QUIT) break;          /* signal, or every input gone */
        if (!front_key(&g, k)) game_input(&g, keymap_command(k), k < 256 ? k : 0);
        int nf = render_fx_frames(&g);
        if (nf) {                          /* hit animations: render once, overlay each frame */
            struct timespec ts = { 0, FX_MS * 1000000L };
            for (int i = 0; i < nf; i++) {
                if (i == 0 || i == FX_STEPS) fx_base(&g, i, BASE);
                memcpy(FB, BASE, sizeof FB);
                render_fx(&g, FB, i);
                plat_present(&FB[0][0], render_palette(), SCR_W, SCR_H);
                nanosleep(&ts, NULL);
            }
        }
    }
    plat_quit();
    return 0;
}
