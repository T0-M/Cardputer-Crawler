/* core/game.h - game state, rules and the turn loop. No I/O. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include "obj.h"

#define MAP_W 48
#define MAP_H 20
#define MAX_MON 32
#define MAX_ITEM 64
#define INV_MAX 26
#define MAX_LEV 10
#define MENU_MAX 40
#define MENU_PER 10     /* menu lines on a page */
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
/* the overworld (dlvl 0) */
#define T_GRASS  '"'
#define T_ROAD   '='
#define T_BRUSH  ';'     /* passable, but slow going */
#define T_TREE   'T'     /* see past, can't walk through */
#define T_WATER  '~'
#define T_TWALL  'W'     /* town and ruin walls */
#define T_HOUSE  'H'     /* timber-framed house walls */
#define T_GATE   'O'     /* a shimmering gate opened by a scroll of return */
#define TOWN_GATE_X 13   /* where the gate home opens in Fenwold, by the shrine */
#define TOWN_GATE_Y 8

enum { DIR_N, DIR_E, DIR_S, DIR_W };
extern const int DIR_DX[4], DIR_DY[4];

enum { CLR_BROWN, CLR_RED, CLR_BLUE, CLR_GREEN, CLR_GREY, CLR_YELLOW, CLR_MAGENTA, CLR_COUNT };

typedef struct {
    int sp, x, y, hp, hpmax, movement, facing;
    uint8_t asleep, flee, alive, track;   /* track: has seen the hero and is hunting */
    uint8_t npc;                          /* townsfolk: NPC table index + 1, never hostile */
    uint8_t conf;                         /* turns of confusion left (a thrown potion): it staggers about */
    uint8_t sleep_t;                      /* turns of drugged sleep left (a thrown potion): nothing wakes it */
} Monster;
/* something drawable on a square: used by the renderer and the maps */
typedef struct { char glyph; uint8_t colour, is_monster; int x, y; int sp, npc, facing; } Thing;   /* sp -1 for items */

enum { CMD_NONE, CMD_FWD, CMD_BACK, CMD_STRAFE_L, CMD_STRAFE_R, CMD_TURN_L, CMD_TURN_R,
       CMD_OPEN, CMD_CLOSE, CMD_WAIT, CMD_LOOK, CMD_FIGHT, CMD_MINIMAP, CMD_FULLMAP,
       CMD_HISTORY, CMD_QUIT, CMD_ANYKEY,
       CMD_INV, CMD_PICKUP, CMD_DROP, CMD_EAT, CMD_QUAFF, CMD_READ, CMD_WIELD, CMD_WEAR,
       CMD_TAKEOFF, CMD_LOOKHERE, CMD_DISCO, CMD_UP, CMD_DOWN, CMD_KICK, CMD_SEARCH,
       CMD_THROW,
       CMD_USE /* Enter: pick up if anything is here, else take the stairs, else open the door ahead */ };
/* per-square flags beside the visible tile */
enum { F_LOCKED = 1, F_SDOOR = 2, F_SCORR = 4, F_NODOOR = 8, F_ROOM = 16, F_BROKEN = 32,
       F_INDOOR = 64 /* overworld: under a roof */, F_TOWN = 128 /* overworld: inside the walls */ };

enum { STATE_PLAY, STATE_DEAD };
enum { UHS_SATIATED, UHS_NOT_HUNGRY, UHS_HUNGRY, UHS_WEAK, UHS_FAINTING };
/* what the next key goes to */
enum { UI_NONE, UI_PROMPT, UI_MENU, UI_TALK };
/* menu kinds: a plain list, or one where a letter picks an item for ui_act */
enum { MENU_LIST, MENU_PICK, MENU_PICKUP, MENU_GAME /* Esc: new game, save and quit, help */ };
/* actions that take an item */
enum { ACT_NONE, ACT_EAT, ACT_QUAFF, ACT_READ, ACT_WIELD, ACT_WEAR, ACT_TAKEOFF, ACT_DROP,
       ACT_IDENTIFY, ACT_EAT_FLOOR, ACT_THROW, ACT_NEWGAME };

typedef struct {
    char tile[MAP_H][MAP_W];
    uint8_t lit[MAP_H][MAP_W], seen[MAP_H][MAP_W], flags[MAP_H][MAP_W];
    Monster mon[MAX_MON]; int n_mon;
    Obj floor[MAX_ITEM]; int n_floor;
    int made;
} LevelSave;

typedef struct {
    char tile[MAP_H][MAP_W];
    uint8_t lit[MAP_H][MAP_W];
    uint8_t seen[MAP_H][MAP_W];
    uint8_t flags[MAP_H][MAP_W];
    Monster mon[MAX_MON]; int n_mon;
    Obj floor[MAX_ITEM]; int n_floor;
    LevelSave saved[MAX_LEV + 1];    /* levels you are not on, by dlvl */
    /* hero */
    int px, py, facing, movement;
    int hp, hpmax, pw, pwmax, ac, xl, exp, gold, dlvl, st, dx, con;
    Obj inv[INV_MAX];                /* slot i is letter 'a'+i; type -1 = empty */
    int w_wep, w_arm[SLOT_COUNT];    /* inventory slot or -1 */
    int uhunger, uhs;
    int sick, confused, helpless;    /* turns left */
    int canchoke;                    /* started this meal satiated */
    char sick_cause[40];
    uint8_t oknown[O_COUNT], appear[O_COUNT];
    /* prompts and menus */
    int ui_mode, ui_act, ui_count, menu_kind, menu_page;
    char ui_prompt[128];
    char menu_title[MSG_LEN];
    char menu_line[MENU_MAX][MSG_LEN]; char menu_key[MENU_MAX]; int menu_n;
    /* conversation (UI_TALK): who, their last reply, the line you're pointing at, topics */
    int talk_mon;                    /* mon[] index */
    char talk_reply[320];
    int talk_sel;
    uint32_t talk_known[8], talk_asked[8];   /* per NPC, a bit per topic */
    int brush;                       /* standing in brush: the next step costs double */
    int gate_lvl, gate_x, gate_y;    /* the open gate back down (scroll of return); gate_lvl 0 = none */
    char gate_under;                 /* the tile the dungeon gate stands on */
    int id_fee;                      /* an identification being paid for (Old Wenna) */
    long turn;
    uint64_t seed;
    int state;
    char killer[48];
    /* messages: this turn's queue, the index shown first, and history */
    char msgs[MAX_MSGS][MSG_LEN]; int n_msgs, msg_cur;
    char hist[HIST_LEN][MSG_LEN]; int n_hist;
    int show_minimap, show_fullmap, show_history, quit;
    char alert_l, alert_r, alert_b;
    /* hit effects from the last input, for the renderer to animate:
       fx_hit = 1 if you hit a monster (on square fx_hx,fx_hy); fx_hurt = times you were hit */
    int fx_hit, fx_hx, fx_hy, fx_hurt;
    int fx_killed;   /* mon[] index + 1 of a monster that hit killed: it stays in view during the slash */
    /* something thrown: fx_fly squares out along fx_fdir to fx_tx,fx_ty; fx_fend 0 lands on the floor,
       1 stops at a creature, 2 stops at a wall; fx_fclr its colour (CLR_*); fx_fpot a flask that breaks */
    int fx_fly, fx_fdir, fx_tx, fx_ty, fx_fend, fx_fclr, fx_fpot, fx_fwep;
} Game;

/* game_test_map = 1 before game_init: the fixed test levels instead of generated ones */
extern int game_test_map;
void game_init(Game *g, uint64_t seed);
/* save.c: one saved game. 0 on success, -1 if it could not be written / no usable save */
int  game_save(const Game *g, const char *path);
int  game_restore(Game *g, const char *path);
void game_command(Game *g, int cmd);
/* cmd from the keymap plus the raw character, which prompts and menus use (27 Esc, 13 Enter) */
void game_input(Game *g, int cmd, int ch);
char game_tile(const Game *g, int x, int y);
int  game_blocks(char t);   /* stops sight: walls, closed doors */
int  game_solid(char t);    /* stops movement: walls, closed doors, trees, water */
enum { TREE_BROAD, TREE_PINE, TREE_BIRCH };
int  game_tree_kind(int x, int y);       /* which kind of tree stands on a T_TREE square */
const char *game_place(const Game *g);   /* "Fenwold Moor", or NULL in the dungeon */
/* talk.c, for the renderer */
const char *npc_name(const Game *g);     /* the NPC you are talking to: "Brother Aldous, keeper of the shrine" */
/* what you can say: lines[] and whether each is new (or a service); returns how many */
int  npc_options(const Game *g, const char **lines, uint8_t *fresh, int max);
int  game_thing_at(const Game *g, int x, int y, Thing *out);   /* monster before item */
int  game_things(const Game *g, Thing *out, int max);
void game_update_vision(Game *g);
/* the top-line text for the current page of messages; returns 1 if --More-- follows */
int  game_msg_page(const Game *g, char *out, int outlen);
void pline(Game *g, const char *fmt, ...);
/* items (items.c) */
void obj_name(const Game *g, const Obj *o, char *buf, int len);   /* "a +1 long sword" */
int  inv_weight(const Game *g);
int  weight_cap(const Game *g);
int  encumbrance(const Game *g);     /* 0 unencumbered .. 5 overloaded */
extern const char *const ENC_NAME[6];
extern const char *const UHS_NAME[5];
/* exposed for tests */
int  mcalcmove(int speed);
int  hero_to_hit(const Game *g, const Monster *m);
int  mon_to_hit(const Game *g, const Monster *m);
long newuexp(int lev);
#endif
