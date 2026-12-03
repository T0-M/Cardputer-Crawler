/* core/save.c - one saved game, written on save-and-quit and read back on the next start.
   The Game struct is plain data (no pointers), so the file is a small header, the RNG
   state and the struct itself. A file from another build (other size or version) is
   ignored rather than misread. */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "rng.h"

#define SAVE_MAGIC   0x43524157u   /* "CRAW" */
#define SAVE_VERSION 2u   /* 2: monsters can be confused or drugged asleep */

typedef struct { uint32_t magic, version, size, pad; uint64_t rng; } SaveHead;

int game_save(const Game *g, const char *path) {
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    SaveHead h = { SAVE_MAGIC, SAVE_VERSION, (uint32_t)sizeof *g, 0, rng_state() };
    int ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(g, sizeof *g, 1, f) == 1;
    ok = (fflush(f) == 0) && ok;
    ok = (fclose(f) == 0) && ok;
    if (!ok || rename(tmp, path) != 0) { remove(tmp); return -1; }   /* never leave half a save */
    return 0;
}

int game_restore(Game *g, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    SaveHead h;
    static Game tmp;                               /* read aside: a short file leaves g alone */
    int ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == SAVE_MAGIC && h.version == SAVE_VERSION
             && h.size == sizeof tmp && fread(&tmp, sizeof tmp, 1, f) == 1;
    fclose(f);
    if (!ok || tmp.state != STATE_PLAY) return -1;
    *g = tmp;
    rng_set_state(h.rng);
    /* screens and effects open at save time start closed */
    g->ui_mode = UI_NONE; g->ui_act = ACT_NONE; g->id_fee = 0;
    g->show_fullmap = g->show_history = 0; g->quit = 0;
    g->fx_hit = g->fx_hurt = g->fx_killed = 0;
    g->n_msgs = g->msg_cur = 0;
    pline(g, "Welcome back. You are where you left off.");
    return 0;
}
