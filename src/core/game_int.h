/* core/game_int.h - shared between game.c and items.c. Not for the renderer. */
#ifndef GAME_INT_H
#define GAME_INT_H
#include "game.h"
Monster *mon_at(Game *g, int x, int y);
int  floor_top(const Game *g, int x, int y);       /* index of the top object there, -1 none */
int  floor_count(const Game *g, int x, int y);
void floor_add(Game *g, const Obj *o);
void floor_remove(Game *g, int i);
Obj  mkobj_random(Game *g);
Obj  mkobj_type(Game *g, int type);
void place_random_obj(Game *g, int x, int y);
void run_world(Game *g);              /* hero has used one action */
int  pass_turns(Game *g, int n, int interruptible);   /* returns turns actually passed */
void hero_die(Game *g, const char *killer);
void recalc_ac(Game *g);
int  acurr_st(const Game *g);
void newuhs(Game *g, int incr);
void healup(Game *g, int nhp, int nxtra, int curesick);
void lesshungry(Game *g, int n);
void items_init(Game *g);
void items_command(Game *g, int cmd);
void items_ui_key(Game *g, int ch);
void game_menu(Game *g);             /* items.c: the Esc menu */
void game_new(Game *g);              /* game.c: abandon this game, start another */
int  wep_damage(const Game *g);       /* rolls */
int  wep_hitbon(const Game *g);
void corpse_drop(Game *g, int sp, int x, int y);
void rot_corpses(Game *g);
void spawn_monster(Game *g, int x, int y, int asleep);
void mklev(Game *g, int dlvl);
int  inv_add(Game *g, const Obj *o);
#define MOOR_MAX_WILD 3                /* wild animals on the moor at once, at most */
int  moor_wild_ok(const Game *g, int x, int y);
int  moor_wild_count(const Game *g);
void overworld_make(Game *g);         /* overworld.c */
void read_return(Game *g);            /* scroll of return (game.c) */
int  use_gate(Game *g);
void identify_prompt(Game *g, int fee);
int  unknown_items(const Game *g);   /* items.c: a paid identification */
void talk_resume(Game *g, const char *reply);
void talk_start(Game *g, Monster *m);
void talk_key(Game *g, int cmd, int ch);
int  npc_colour(int npc);
const char *npc_label(int npc);
void throw_obj(Game *g, Obj o, int range);   /* game.c: one object, flying the way you face */
int  clear_line(const Game *g, int x0, int y0, int x1, int y1);
#endif
