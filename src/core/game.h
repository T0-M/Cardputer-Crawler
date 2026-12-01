/* core/game.h - game state, rules and the turn loop. No I/O. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>

#define MAP_W 32
#define MAP_H 20
#define MAX_MON 32
#define MAX_ITEM 48
#define MSG_LEN 64
#define MAX_MSGS 12
#define HIST_LEN 16
#define NORMAL_SPEED 12

#define T_WALL   '#'
#define T_FLOOR  '.'
#define T_DOOR_C '+'
#define T_DOOR_O '\''
#define T_DOWN   '>'
#define T_UP     '<'

enum { DIR_N, DIR_E, DIR_S, DIR_W };
extern const int DIR_DX[4], DIR_DY[4];

enum { CLR_BROWN, CLR_RED, CLR_BLUE, CLR_GREEN, CLR_GREY, CLR_YELLOW, CLR_MAGENTA, CLR_COUNT };

typedef struct { char glyph; uint8_t colour; int x, y; char name[32]; } Item;
typedef struct {
    int sp, x, y, hp, hpmax, movement, facing;
    uint8_t asleep, flee, alive;
} Monster;
/* something drawable on a square: used by the renderer and the maps */
typedef struct { char glyph; uint8_t colour, is_monster; int x, y; } Thing;

enum { CMD_NONE, CMD_FWD, CMD_BACK, CMD_STRAFE_L, CMD_STRAFE_R, CMD_TURN_L, CMD_TURN_R,
       CMD_OPEN, CMD_CLOSE, CMD_WAIT, CMD_LOOK, CMD_FIGHT, CMD_MINIMAP, CMD_FULLMAP,
       CMD_HISTORY, CMD_QUIT, CMD_ANYKEY };

enum { STATE_PLAY, STATE_DEAD };

typedef struct {
    char tile[MAP_H][MAP_W];
    uint8_t lit[MAP_H][MAP_W];
    uint8_t seen[MAP_H][MAP_W];
    Monster mon[MAX_MON]; int n_mon;
    Item item[MAX_ITEM];  int n_item;
    /* hero */
    int px, py, facing, movement;
    int hp, hpmax, pw, pwmax, ac, xl, exp, gold, dlvl, st, dx;
    int wep_dice, wep_ench;          /* long sword d8, +1 */
    long turn;
    uint64_t seed;
    int state;
    char killer[48];
    /* messages: this turn's queue, the index shown first, and history */
    char msgs[MAX_MSGS][MSG_LEN]; int n_msgs, msg_cur;
    char hist[HIST_LEN][MSG_LEN]; int n_hist;
    int show_minimap, show_fullmap, show_history, quit;
    char alert_l, alert_r, alert_b;
} Game;

void game_init(Game *g, uint64_t seed);
void game_command(Game *g, int cmd);
char game_tile(const Game *g, int x, int y);
int  game_blocks(char t);
int  game_thing_at(const Game *g, int x, int y, Thing *out);   /* monster before item */
int  game_things(const Game *g, Thing *out, int max);
void game_update_vision(Game *g);
/* the top-line text for the current page of messages; returns 1 if --More-- follows */
int  game_msg_page(const Game *g, char *out, int outlen);
void pline(Game *g, const char *fmt, ...);
/* exposed for tests */
int  mcalcmove(int speed);
int  hero_to_hit(const Game *g, const Monster *m);
int  mon_to_hit(const Game *g, const Monster *m);
long newuexp(int lev);
#endif
