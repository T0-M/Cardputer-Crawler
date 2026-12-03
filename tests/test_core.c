/* tests/test_core.c - unit tests: movement, doors, alerts, formulas, speed system,
   combat, death and restart, messages, determinism. */
#include "../src/core/game.h"
#include "../src/core/game_int.h"
#include "../src/core/monst.h"
#include "../src/core/rng.h"
#include "../src/core/obj.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static Game g, h;
static void quiet(Game *x) { x->n_mon = 0; }   /* remove monsters for pure movement tests */
static void put_mon(Game *x, int sp, int mx, int my, int facing) {
    Monster *m = &x->mon[x->n_mon++]; memset(m, 0, sizeof *m);
    m->sp = sp; m->x = mx; m->y = my; m->alive = 1; m->facing = facing; m->hp = m->hpmax = 3; m->movement = 0;
}
static void key(Game *x, int cmd, int ch) {   /* pages away any --More-- first, like a player */
    char p[160];
    for (int i = 0; i < 20 && game_msg_page(x, p, sizeof p); i++) game_input(x, CMD_NONE, 0);
    game_input(x, cmd, ch);
}
static int give(Game *x, int type, int spe, int buc, int quan) {   /* into the first free slot */
    for (int i = 0; i < INV_MAX; i++) if (x->inv[i].type < 0) {
        memset(&x->inv[i], 0, sizeof(Obj));
        x->inv[i].type = (int16_t)type; x->inv[i].spe = (int8_t)spe; x->inv[i].buc = (uint8_t)buc;
        x->inv[i].quan = (int16_t)quan; x->inv[i].corpsenm = -1; return i;
    }
    return -1;
}
static void drop_on(Game *x, int type, int px, int py) {
    Obj o; memset(&o, 0, sizeof o); o.type = (int16_t)type; o.quan = 1; o.corpsenm = -1;
    o.x = (int16_t)px; o.y = (int16_t)py; x->floor[x->n_floor++] = o;
}
static void key(Game *x, int cmd, int ch);
/* generated games start on the overworld: walk onto the cistern stair and go down */
static void to_dungeon(Game *x) {
    for (int y = 0; y < MAP_H; y++) for (int xx = 0; xx < MAP_W; xx++) if (x->tile[y][xx] == T_DOWN) { x->px = xx; x->py = y; }
    key(x, CMD_DOWN, '>');
}
static int msgs_contain(const Game *x, const char *s) {
    for (int i = 0; i < x->n_msgs; i++) if (strstr(x->msgs[i], s)) return 1;
    return 0;
}
int main(void) {
    game_test_map = 1;
    /* --- movement --- */
    game_init(&g, 1); quiet(&g);
    CHECK(g.px == 15 && g.py == 17 && g.facing == DIR_N && g.turn == 0);
    game_command(&g, CMD_FWD);  CHECK(g.py == 16 && g.turn == 1);
    game_command(&g, CMD_TURN_R); CHECK(g.facing == DIR_E && g.turn == 1);   /* turning is free */
    game_command(&g, CMD_TURN_L); game_command(&g, CMD_TURN_L); CHECK(g.facing == DIR_W);
    game_command(&g, CMD_TURN_R);
    game_command(&g, CMD_STRAFE_L); CHECK(g.px == 15 && g.turn == 1 && msgs_contain(&g, "wall"));
    game_command(&g, CMD_BACK); CHECK(g.py == 17 && g.turn == 2);
    /* --- doors --- */
    game_init(&g, 1); quiet(&g); g.px = 15; g.py = 3; g.facing = DIR_W;
    game_command(&g, CMD_FWD); CHECK(g.px == 15 && msgs_contain(&g, "closed"));
    for (int i = 0; i < 20 && g.tile[3][14] != T_DOOR_O; i++) game_command(&g, CMD_OPEN);
    CHECK(g.tile[3][14] == T_DOOR_O);   /* doors can stick */
    game_command(&g, CMD_FWD); CHECK(g.px == 14);
    game_command(&g, CMD_BACK); game_command(&g, CMD_CLOSE); CHECK(g.tile[3][14] == T_DOOR_C);
    /* Enter: opens the door you face, unless something is underfoot to pick up first */
    for (int i = 0; i < 20 && g.tile[3][14] != T_DOOR_O; i++) key(&g, CMD_USE, 13);
    CHECK(g.tile[3][14] == T_DOOR_O);
    game_command(&g, CMD_CLOSE); CHECK(g.tile[3][14] == T_DOOR_C);
    drop_on(&g, O_DAGGER, g.px, g.py);
    { int nf = g.n_floor; key(&g, CMD_USE, 13);
      CHECK(g.n_floor == nf - 1 && g.tile[3][14] == T_DOOR_C); }   /* picked up, door untouched */
    { int t = (int)g.turn; key(&g, CMD_USE, 13); CHECK(g.turn > t || g.tile[3][14] == T_DOOR_O); }
    for (int i = 0; i < 20 && g.tile[3][14] != T_DOOR_O; i++) key(&g, CMD_USE, 13);
    CHECK(g.tile[3][14] == T_DOOR_O);                              /* next presses open it */
    { g.facing = DIR_N; key(&g, CMD_USE, 13); CHECK(msgs_contain(&g, "nothing") || msgs_contain(&g, "here")); }
    /* --- formulas --- */
    CHECK(newuexp(1) == 20 && newuexp(2) == 40 && newuexp(9) == 5120 && newuexp(10) == 10000);
    game_init(&g, 1); quiet(&g);
    put_mon(&g, SP_JACKAL, 15, 16, DIR_S);              /* jackal ahead, facing us */
    /* 1 + abon(St16,Dx14,XL1 -> +1) + AC 7 + XL 1 + sword +1 = 11 */
    CHECK(hero_to_hit(&g, &g.mon[0]) == 11);
    g.mon[0].asleep = 1; CHECK(hero_to_hit(&g, &g.mon[0]) == 13);
    g.mon[0].asleep = 0; g.mon[0].facing = DIR_N;       /* we are behind it */
    CHECK(hero_to_hit(&g, &g.mon[0]) == 15);
    g.mon[0].facing = DIR_E; CHECK(hero_to_hit(&g, &g.mon[0]) == 13);   /* side */
    /* monster vs us: AC 6 + 10 + level 0 = 16; from behind +4 */
    CHECK(mon_to_hit(&g, &g.mon[0]) == 16);
    g.mon[0].y = 18; CHECK(mon_to_hit(&g, &g.mon[0]) == 20);
    CHECK(species_xp(SP_JACKAL) == 1 && species_xp(SP_BAT) == 6 && species_xp(SP_GNOME) == 7);
    /* --- speed system: average actions per turn ~ speed/12 --- */
    rng_seed(42);
    int speeds[3] = { 6, 12, 22 };
    for (int s = 0; s < 3; s++) {
        long tot = 0; for (int i = 0; i < 12000; i++) tot += mcalcmove(speeds[s]);
        double per_turn = tot / 12000.0 / NORMAL_SPEED, want = speeds[s] / 12.0;
        CHECK(per_turn > want - 0.03 && per_turn < want + 0.03);
        int v = mcalcmove(speeds[s]); CHECK(v % NORMAL_SPEED == 0);
    }
    /* --- combat: kill a weak jackal, corpse and XP --- */
    game_init(&g, 7); quiet(&g);
    put_mon(&g, SP_JACKAL, 15, 16, DIR_S); g.mon[0].hp = 1;
    for (int i = 0; i < 40 && g.mon[0].alive; i++) game_command(&g, CMD_FWD);
    CHECK(!g.mon[0].alive && g.exp == 1);
    { Thing t; CHECK(!game_thing_at(&g, 15, 16, &t) || t.glyph == '%'); }   /* a corpse, sometimes */
    /* stepping or strafing into a monster you aren't facing costs nothing */
    game_init(&g, 3); quiet(&g); put_mon(&g, SP_RAT, 16, 17, DIR_W);
    game_command(&g, CMD_STRAFE_R); CHECK(g.turn == 0 && msgs_contain(&g, "face"));
    CHECK(g.alert_r == 'r');   /* the rat beside us shows in the alerts */
    /* --- monsters chase along corridors and attack --- */
    game_init(&g, 5); quiet(&g); put_mon(&g, SP_JACKAL, 15, 13, DIR_S);
    for (int i = 0; i < 6; i++) game_command(&g, CMD_WAIT);
    CHECK(g.mon[0].x == 15 && g.mon[0].y == 16);        /* came down the corridor to us */
    /* --- death and restart --- */
    game_init(&g, 9); quiet(&g); put_mon(&g, SP_GNOME, 15, 16, DIR_S); g.hp = 1;
    for (int i = 0; i < 60 && g.state == STATE_PLAY; i++) game_command(&g, CMD_WAIT);
    CHECK(g.state == STATE_DEAD && strstr(g.killer, "gnome"));
    for (int i = 0; i < 5 && g.state == STATE_DEAD; i++) game_command(&g, CMD_ANYKEY);
    CHECK(g.state == STATE_PLAY && g.turn == 0 && g.hp == 16 && g.seed == 10);
    /* --- regeneration: 1 HP every 15 turns at level 1 --- */
    game_init(&g, 1); quiet(&g); g.hp = 10;
    for (int i = 0; i < 15; i++) game_command(&g, CMD_WAIT);
    CHECK(g.turn == 15 && g.hp == 11);
    /* --- --More-- paging --- */
    game_init(&g, 1); quiet(&g); g.n_msgs = 0;
    for (int i = 0; i < 4; i++) pline(&g, "This is a fairly long message number %d.", i);
    { char p[128]; CHECK(game_msg_page(&g, p, sizeof p) == 1 && strstr(p, "--More--"));
      game_command(&g, CMD_ANYKEY); CHECK(g.msg_cur == 1);
      game_command(&g, CMD_ANYKEY); game_command(&g, CMD_ANYKEY);
      CHECK(game_msg_page(&g, p, sizeof p) == 0 && strstr(p, "number 3")); }
    /* --- determinism: same seed and keys give the same game --- */
    int keys[] = { CMD_FWD, CMD_FWD, CMD_FIGHT, CMD_FIGHT, CMD_WAIT, CMD_FIGHT, CMD_TURN_L, CMD_FWD, CMD_FIGHT };
    game_init(&g, 123); game_init(&h, 123);
    for (int i = 0; i < 9; i++) { game_command(&g, keys[i]); }
    game_init(&h, 123);
    for (int i = 0; i < 9; i++) { game_command(&h, keys[i]); }
    CHECK(g.hp == h.hp && g.turn == h.turn && g.px == h.px && g.exp == h.exp);

    /* ===== Milestone 3: items ===== */
    /* starting kit: sword wielded, ring mail and helmet worn, AC 6 */
    game_init(&g, 1);
    CHECK(g.inv[0].type == O_LONG_SWORD && g.w_wep == 0 && g.ac == 6 && g.inv[4].quan == 2);
    { char b[64]; obj_name(&g, &g.inv[0], b, sizeof b); CHECK(!strcmp(b, "an uncursed +1 long sword")); }
    { char b[64]; obj_name(&g, &g.inv[4], b, sizeof b); CHECK(!strcmp(b, "2 uncursed food rations")); }
    /* pick up: one object goes straight to the first free letter and takes a turn */
    game_init(&g, 1); quiet(&g); g.n_floor = 0;
    drop_on(&g, O_DAGGER, 15, 17);
    key(&g, CMD_PICKUP, ','); CHECK(g.n_floor == 0 && g.inv[5].type == O_DAGGER && g.turn == 1);
    /* identical daggers stack */
    g.inv[5].known = g.inv[1].known; g.inv[5].bknown = g.inv[1].bknown; g.inv[5].spe = g.inv[1].spe;
    drop_on(&g, O_DAGGER, 15, 17); g.floor[0].known = g.inv[1].known; g.floor[0].bknown = g.inv[1].bknown;
    key(&g, CMD_PICKUP, ','); CHECK(g.inv[1].quan == 2);
    /* several objects open a menu; letters pick, Esc closes and the turn passes once */
    game_init(&g, 1); quiet(&g); g.n_floor = 0;
    drop_on(&g, O_APPLE, 15, 17); drop_on(&g, O_CARROT, 15, 17); drop_on(&g, O_GOLD, 15, 17); g.floor[2].quan = 30;
    key(&g, CMD_PICKUP, ','); CHECK(g.ui_mode == UI_MENU && g.menu_n == 3);
    key(&g, CMD_ANYKEY, 'c'); CHECK(g.gold == 42);
    key(&g, CMD_ANYKEY, 'a'); CHECK(g.inv[5].type == O_APPLE);
    key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE && g.turn == 1 && g.n_floor == 1);
    /* drop: the item lands on our square; worn armour can't be dropped */
    key(&g, CMD_DROP, 'd'); CHECK(g.ui_mode == UI_PROMPT && strstr(g.ui_prompt, "[abef or ?*]"));
    key(&g, CMD_ANYKEY, 'c'); CHECK(g.inv[2].type == O_RING_MAIL && g.ui_mode == UI_PROMPT);   /* still asking */
    key(&g, CMD_ANYKEY, 'f'); CHECK(g.inv[5].type < 0 && g.n_floor == 2);
    /* eating a ration: 5 turns, 800 nutrition, one fewer in the stack */
    game_init(&g, 1); quiet(&g); g.n_floor = 0;
    key(&g, CMD_EAT, 'e'); key(&g, CMD_ANYKEY, 'e');
    CHECK(g.inv[4].quan == 1 && g.uhunger == 900 + 800 - 4 && g.turn == 4);
    CHECK(g.uhs == UHS_SATIATED);
    /* an interrupted meal leaves a partly eaten ration that remembers its nutrition */
    game_init(&g, 1); quiet(&g); g.n_floor = 0;
    put_mon(&g, SP_JACKAL, 15, 15, DIR_S);
    key(&g, CMD_EAT, 'e'); key(&g, CMD_ANYKEY, 'e');
    { int pe = -1; for (int i = 0; i < INV_MAX; i++) if (g.inv[i].type == O_FOOD_RATION && g.inv[i].eaten) pe = i;
      CHECK(pe >= 0 && g.inv[pe].eaten > 0 && g.inv[pe].eaten < 800); }
    /* hunger: states and the Weak strength penalty */
    game_init(&g, 1); quiet(&g); g.uhunger = 151;
    game_command(&g, CMD_WAIT);
    CHECK(g.uhs == UHS_HUNGRY && msgs_contain(&g, "hungry"));
    g.uhunger = 51; game_command(&g, CMD_WAIT); CHECK(g.uhs == UHS_WEAK);
    /* starvation */
    game_init(&g, 1); quiet(&g); g.uhunger = -230; g.uhs = UHS_FAINTING; g.helpless = 1;
    for (int i = 0; i < 20 && g.state == STATE_PLAY; i++) game_command(&g, CMD_WAIT);
    CHECK(g.state == STATE_DEAD && strstr(g.killer, "starved"));
    /* choking: start satiated and overeat */
    { int died = 0, vomited = 0;
      for (int s = 0; s < 40; s++) {
        game_init(&g, 100 + (uint64_t)s); quiet(&g); g.n_floor = 0; g.uhunger = 1900; g.uhs = UHS_SATIATED;
        key(&g, CMD_EAT, 'e'); key(&g, CMD_ANYKEY, 'e');
        died += g.state == STATE_DEAD; vomited += g.state == STATE_PLAY;
      }
      CHECK(died > 30 && vomited >= 1 && strstr(g.killer, "") != NULL); }
    /* rotten corpse: tainted gives deadly food poisoning */
    game_init(&g, 2); quiet(&g); g.n_floor = 0;
    drop_on(&g, O_CORPSE, 15, 17); g.floor[0].corpsenm = SP_JACKAL; g.floor[0].age = -600;
    key(&g, CMD_EAT, 'e'); CHECK(g.ui_mode == UI_PROMPT && strstr(g.ui_prompt, "jackal corpse"));
    key(&g, CMD_ANYKEY, 'y'); CHECK(g.sick >= 10 && g.sick <= 19);
    for (int i = 0; i < 25 && g.state == STATE_PLAY; i++) game_command(&g, CMD_WAIT);
    CHECK(g.state == STATE_DEAD && strstr(g.killer, "food poisoning"));
    /* potions: healing heals, raises max HP when it overflows, and becomes known */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_POT_HEALING, 0, BUC_UNCURSED, 1); char b[64];
      obj_name(&g, &g.inv[s], b, sizeof b); CHECK(strstr(b, "potion") && !strstr(b, "healing"));
      key(&g, CMD_QUAFF, 'q'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(g.hpmax == 17 && g.hp == 17 && g.oknown[O_POT_HEALING]); }
    /* booze isn't identified by drinking it */
    { int s = give(&g, O_POT_BOOZE, 0, BUC_UNCURSED, 1);
      key(&g, CMD_QUAFF, 'q'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(!g.oknown[O_POT_BOOZE] && g.confused > 0); }
    /* sleeping: helpless for 25..34 turns */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_POT_SLEEPING, 0, BUC_UNCURSED, 1);
      key(&g, CMD_QUAFF, 'q'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(g.turn >= 26 && g.turn <= 35 && g.helpless == 0); }
    /* each game deals different appearances */
    game_init(&g, 1); game_init(&h, 2);
    { int diff = 0; for (int t = O_POT_FIRST; t <= O_SCR_LAST; t++) diff += g.appear[t] != h.appear[t]; CHECK(diff > 0); }
    /* scrolls: enchant weapon on +1 long sword makes +2; identify one item */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_SCR_ENCHANT_WEAPON, 0, BUC_UNCURSED, 1);
      key(&g, CMD_READ, 'r'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(g.inv[0].spe == 2 && g.oknown[O_SCR_ENCHANT_WEAPON]); }
    { int p = give(&g, O_POT_SICKNESS, 0, BUC_UNCURSED, 1); g.inv[p].bknown = 0;
      int s = give(&g, O_SCR_IDENTIFY, 0, BUC_CURSED, 1);
      key(&g, CMD_READ, 'r'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(g.oknown[O_SCR_IDENTIFY]);
      if (g.ui_mode == UI_PROMPT) key(&g, CMD_ANYKEY, (char)('a' + p));
      CHECK(g.oknown[O_POT_SICKNESS] && g.inv[p].bknown); }
    /* magic mapping reveals the layout */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_SCR_MAGIC_MAPPING, 0, BUC_UNCURSED, 1);
      key(&g, CMD_READ, 'r'); key(&g, CMD_ANYKEY, (char)('a' + s)); CHECK(g.seen[10][25] && g.seen[3][10]); }
    /* wear and take off; cursed armour stays on */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_SMALL_SHIELD, 1, BUC_UNCURSED, 1);
      key(&g, CMD_WEAR, 'W'); key(&g, CMD_ANYKEY, (char)('a' + s)); CHECK(g.ac == 4 && g.inv[s].known);
      key(&g, CMD_TAKEOFF, 'T'); CHECK(g.ui_mode == UI_PROMPT);
      key(&g, CMD_ANYKEY, (char)('a' + s)); CHECK(g.ac == 6);
      g.inv[s].buc = BUC_CURSED;
      key(&g, CMD_WEAR, 'W'); key(&g, CMD_ANYKEY, (char)('a' + s));
      key(&g, CMD_TAKEOFF, 'T'); key(&g, CMD_ANYKEY, (char)('a' + s));
      CHECK(g.ac == 4 && g.inv[s].bknown && msgs_contain(&g, "cursed")); }
    /* ring mail takes 5 turns to put on */
    game_init(&g, 1); quiet(&g);
    key(&g, CMD_TAKEOFF, 'T'); key(&g, CMD_ANYKEY, 'c'); CHECK(g.ac == 9 && g.turn == 5);
    /* cursed weapons weld */
    game_init(&g, 1); quiet(&g);
    { int s = give(&g, O_AXE, 0, BUC_CURSED, 1);
      key(&g, CMD_WIELD, 'w'); key(&g, CMD_ANYKEY, (char)('a' + s)); CHECK(g.w_wep == s && g.inv[s].bknown);
      key(&g, CMD_WIELD, 'w'); key(&g, CMD_ANYKEY, 'a'); CHECK(g.w_wep == s && msgs_contain(&g, "welded")); }
    /* weight: capacity and encumbrance slow you down */
    game_init(&g, 1); quiet(&g);
    CHECK(weight_cap(&g) == 25 * 30 + 50 && encumbrance(&g) == 0);
    { int s = give(&g, O_TWO_HANDED_SWORD, 0, 0, 3); (void)s; CHECK(encumbrance(&g) == 1);
      for (int i = 0; i < 8; i++) game_command(&g, CMD_WAIT);
      CHECK(g.turn > 9); }
    /* stairs: down to level 2 and back, and level 1 is kept as you left it */
    game_init(&g, 1); quiet(&g); g.px = 26; g.py = 4; g.n_floor = 0;
    drop_on(&g, O_APPLE, 25, 4);
    key(&g, CMD_DOWN, '>'); CHECK(g.dlvl == 2 && g.tile[g.py][g.px] == T_UP);
    key(&g, CMD_UP, '<'); CHECK(g.dlvl == 1 && g.px == 26 && g.py == 4 && g.n_floor == 1);
    key(&g, CMD_UP, '<'); CHECK(g.dlvl == 1 && msgs_contain(&g, "There are no stairs up"));
    /* Esc cancels a prompt without using time */
    game_init(&g, 1); quiet(&g);
    key(&g, CMD_EAT, 'e'); key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE && g.turn == 0);

    /* ===== Milestone 4: dungeon generation ===== */
    game_test_map = 0;
    { int ok_stairs = 0, ok_conn = 0, n = 60, monsters = 0, objects = 0, secrets = 0, locked = 0, border_bad = 0, mon_bad = 0;
      for (int sd = 1; sd <= n; sd++) {
        game_init(&g, (uint64_t)sd); to_dungeon(&g);
        int up = 0, down = 0, dx = -1, dy = -1;
        for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) {
            up += g.tile[y][x] == T_UP; down += g.tile[y][x] == T_DOWN;
            if (g.tile[y][x] == T_DOWN) { dx = x; dy = y; }
            secrets += (g.flags[y][x] & (F_SDOOR | F_SCORR)) != 0;
            locked += (g.flags[y][x] & F_LOCKED) != 0;
            if ((x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1) && g.tile[y][x] != T_WALL) border_bad++;
        }
        ok_stairs += up == 1 && down == 1 && g.tile[g.py][g.px] == T_UP;
        /* walkable from the up stairs to the down stairs if hidden things count as open */
        static uint8_t vis[MAP_H][MAP_W]; static int q[MAP_W * MAP_H]; memset(vis, 0, sizeof vis);
        int h = 0, tq = 0; q[tq++] = g.py * MAP_W + g.px; vis[g.py][g.px] = 1; int found = 0;
        while (h < tq) { int x = q[h] % MAP_W, y = q[h++] / MAP_W; if (x == dx && y == dy) found = 1;
          for (int d = 0; d < 4; d++) { int nx = x + DIR_DX[d], ny = y + DIR_DY[d];
            if (nx < 0 || ny < 0 || nx >= MAP_W || ny >= MAP_H || vis[ny][nx]) continue;
            if (g.tile[ny][nx] == T_WALL && !(g.flags[ny][nx] & (F_SDOOR | F_SCORR))) continue;
            vis[ny][nx] = 1; q[tq++] = ny * MAP_W + nx; } }
        ok_conn += found;
        for (int i = 0; i < g.n_mon; i++) if (g.mon[i].alive) { monsters++; mon_bad += SPECIES[g.mon[i].sp].lvl > (1 + 1) / 2; }
        objects += g.n_floor;
      }
      CHECK(ok_stairs == n && ok_conn == n && border_bad == 0 && mon_bad == 0);
      CHECK(monsters > n / 2 && objects > n && secrets > 0 && locked > 0); }
    /* the same seed builds the same level */
    game_init(&g, 42); to_dungeon(&g); game_init(&h, 42); to_dungeon(&h); CHECK(!memcmp(g.tile, h.tile, sizeof g.tile));
    /* deeper levels: going down keeps each level, and monsters get tougher */
    game_init(&g, 5); to_dungeon(&g);
    { int maxlvl = 0;
      for (int lv = 2; lv <= MAX_LEV; lv++) {
        for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_DOWN) { g.px = x; g.py = y; }
        g.n_mon = 0; key(&g, CMD_DOWN, '>');
        CHECK(g.dlvl == lv && g.tile[g.py][g.px] == T_UP);
        g.xl = lv;   /* pretend we kept up */
        for (int i = 0; i < g.n_mon; i++) if (g.mon[i].alive && SPECIES[g.mon[i].sp].lvl > maxlvl) maxlvl = SPECIES[g.mon[i].sp].lvl;
      }
      CHECK(maxlvl >= 2);
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_DOWN) { g.px = x; g.py = y; }
      key(&g, CMD_DOWN, '>'); CHECK(g.dlvl == MAX_LEV && msgs_contain(&g, "Rubble"));
      char before[MAP_H][MAP_W]; g.n_mon = 0;
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_UP) { g.px = x; g.py = y; }
      key(&g, CMD_UP, '<'); memcpy(before, g.tile, sizeof before); g.n_mon = 0;
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_DOWN) { g.px = x; g.py = y; }
      key(&g, CMD_DOWN, '>'); g.n_mon = 0;
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_UP) { g.px = x; g.py = y; }
      key(&g, CMD_UP, '<'); CHECK(!memcmp(before, g.tile, sizeof before)); }
    /* new monsters turn up over time (about 1 in 70 turns) */
    game_init(&g, 9); to_dungeon(&g); g.n_mon = 0; g.hp = 999; g.hpmax = 999;
    for (int i = 0; i < 400 && g.state == STATE_PLAY; i++) { key(&g, CMD_WAIT, '.'); g.uhunger = 900; g.hp = 999; }
    { int alive = 0; for (int i = 0; i < g.n_mon; i++) alive += g.mon[i].alive; CHECK(g.n_mon >= 2); (void)alive; }
    /* ===== Milestone 5: the overworld ===== */
    game_init(&g, 3);
    CHECK(g.dlvl == 0 && g.tile[g.py][g.px] == T_ROAD && game_place(&g) != NULL);
    { int npcs = 0; for (int i = 0; i < g.n_mon; i++) npcs += g.mon[i].alive && g.mon[i].npc; CHECK(npcs == 4); }
    /* the cistern stair goes down to level 1, and level 1's up stair comes back to it */
    { int sx = 0, sy = 0;
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_DOWN) { sx = x; sy = y; }
      to_dungeon(&g); CHECK(g.dlvl == 1 && g.tile[g.py][g.px] == T_UP);
      g.n_mon = 0; key(&g, CMD_USE, 13);
      CHECK(g.dlvl == 0 && g.px == sx && g.py == sy && msgs_contain(&g, "daylight")); }
    /* trees and water stop you; brush costs two turns a step */
    game_init(&g, 3);
    for (int i = 0; i < g.n_mon; i++) if (!g.mon[i].npc) g.mon[i].alive = 0;
    g.px = 2; g.py = 16; g.facing = DIR_E;  /* brush at (2,16)? set it up by hand */
    g.tile[16][3] = T_BRUSH; g.tile[16][4] = T_TREE; g.tile[16][2] = T_GRASS;
    { long t0 = g.turn; key(&g, CMD_FWD, 0); CHECK(g.px == 3 && g.turn - t0 == 2 && msgs_contain(&g, "brush")); }
    { long t0 = g.turn; key(&g, CMD_FWD, 0); CHECK(g.px == 3 && g.turn == t0 && msgs_contain(&g, "trees")); }
    g.tile[15][3] = T_WATER; g.facing = DIR_N;
    { key(&g, CMD_FWD, 0); CHECK(g.py == 16 && msgs_contain(&g, "swim")); }
    /* talking: walk into townsfolk, ask by keyword, Tab completes, buy food, leave */
    game_init(&g, 3);
    { Monster *m = NULL;
      for (int i = 0; i < g.n_mon; i++) if (g.mon[i].npc == 1) m = &g.mon[i];   /* Marta at the inn */
      CHECK(m != NULL);
      g.px = m->x; g.py = m->y + 1; g.facing = DIR_N;
      long t0 = g.turn;
      key(&g, CMD_FWD, 0);
      CHECK(g.ui_mode == UI_TALK && g.turn == t0 && g.px == m->x && strstr(npc_name(&g), "Marta"));
      const char *w[12]; uint8_t fr[12];
      CHECK(npc_options(&g, w, fr, 12) == 4 && strstr(w[3], "Farewell"));   /* name, job, mark, bye */
      key(&g, CMD_NONE, '2'); CHECK(strstr(g.talk_reply, "bread") && npc_options(&g, w, fr, 12) == 5);
      CHECK(strstr(w[2], "bread") && fr[2] && !fr[3]);                       /* new lines first, asked ones after */
      key(&g, CMD_BACK, 0); key(&g, CMD_BACK, 0); CHECK(g.talk_sel == 2);
      key(&g, CMD_NONE, 13); CHECK(strstr(g.talk_reply, "ration"));
      int gold0 = g.gold, food0 = 0, food1 = 0;
      for (int i = 0; i < INV_MAX; i++) if (g.inv[i].type == O_FOOD_RATION) food0 += g.inv[i].quan;
      { int k = npc_options(&g, w, fr, 12), pick = -1;
        for (int i = 0; i < k; i++) if (strstr(w[i], "buy")) pick = i;
        CHECK(pick >= 0); key(&g, CMD_NONE, '1' + pick); }
      for (int i = 0; i < INV_MAX; i++) if (g.inv[i].type == O_FOOD_RATION) food1 += g.inv[i].quan;
      CHECK(g.gold == gold0 - 8 && food1 == food0 + 1 && g.ui_mode == UI_TALK);
      key(&g, CMD_NONE, '9'); CHECK(g.ui_mode == UI_TALK);                      /* no line 9: nothing happens */
      key(&g, CMD_FWD, 0); CHECK(g.talk_sel == npc_options(&g, w, fr, 12) - 1); /* Up wraps to Farewell */
      key(&g, CMD_NONE, 13);
      CHECK(g.ui_mode == UI_NONE && msgs_contain(&g, "jackals"));
      key(&g, CMD_FIGHT, 'F'); CHECK(g.turn == t0 && msgs_contain(&g, "strike") && m->alive);
      key(&g, CMD_USE, 13); CHECK(g.ui_mode == UI_TALK);
      key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE); }
    /* the moor near town stays quiet: few animals, none near the walls or the road, no packs */
    { int okc = 0, worst = 0, near = 0;
      game_init(&g, 3);
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) okc += moor_wild_ok(&g, x, y);
      for (int sd = 1; sd <= 30; sd++) {
          game_init(&g, (uint64_t)sd); g.hp = g.hpmax = 999;
          for (int i = 0; i < g.n_mon; i++) if (g.mon[i].alive && !g.mon[i].npc && !moor_wild_ok(&g, g.mon[i].x, g.mon[i].y)) near++;
          for (int t = 0; t < 300 && g.state == STATE_PLAY; t++) { key(&g, CMD_WAIT, '.'); g.uhunger = 900; g.hp = 999; }
          int c = moor_wild_count(&g); if (c > worst) worst = c;
      }
      CHECK(okc > 60 && near == 0 && worst <= MOOR_MAX_WILD); }
    /* scroll of return: home to town, a gate left behind; the town gate takes you back and closes */
    game_init(&g, 3); to_dungeon(&g); g.n_mon = 0;
    { int sl = give(&g, O_SCR_RETURN, 0, BUC_UNCURSED, 1);
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_FLOOR && abs(x - g.px) + abs(y - g.py) > 3) { g.px = x; g.py = y; }
      int dx = g.px, dy = g.py;
      key(&g, CMD_READ, 'r'); key(&g, CMD_NONE, 'a' + sl);
      CHECK(g.dlvl == 0 && g.gate_lvl == 1 && g.tile[TOWN_GATE_Y][TOWN_GATE_X] == T_GATE && g.saved[1].tile[dy][dx] == T_GATE);
      CHECK(g.px == TOWN_GATE_X - 1 && g.py == TOWN_GATE_Y && g.facing == DIR_E && g.oknown[O_SCR_RETURN]);
      for (int i = 0; i < g.n_mon; i++) if (!g.mon[i].npc) g.mon[i].alive = 0;
      key(&g, CMD_FWD, 0);
      CHECK(g.dlvl == 1 && g.px == dx && g.py == dy && g.tile[dy][dx] == T_FLOOR && g.gate_lvl == 0);
      CHECK(g.saved[0].tile[TOWN_GATE_Y][TOWN_GATE_X] == T_ROAD);
      /* reading it on the moor does nothing but use it up */
      game_init(&g, 3); sl = give(&g, O_SCR_RETURN, 0, BUC_UNCURSED, 1);
      key(&g, CMD_READ, 'r'); key(&g, CMD_NONE, 'a' + sl);
      CHECK(g.dlvl == 0 && g.gate_lvl == 0 && g.inv[sl].type < 0); }
    /* Aldous sells it; Wenna identifies for a fee */
    game_init(&g, 3); g.gold = 100;
    { Monster *m = NULL; for (int i = 0; i < g.n_mon; i++) if (g.mon[i].npc == 2) m = &g.mon[i];
      g.px = m->x - 1; g.py = m->y; g.facing = DIR_E; key(&g, CMD_FWD, 0); CHECK(g.ui_mode == UI_TALK);
      key(&g, CMD_NONE, '2');                                   /* job: mentions return */
      const char *w[12]; uint8_t fr[12]; int n = npc_options(&g, w, fr, 12), pick = -1;
      for (int i = 0; i < n; i++) if (strstr(w[i], "return")) pick = i;
      CHECK(pick >= 0); key(&g, CMD_NONE, '1' + pick);
      int have = 0; for (int i = 0; i < INV_MAX; i++) have += g.inv[i].type == O_SCR_RETURN;
      CHECK(have == 1 && g.gold == 75 && g.oknown[O_SCR_RETURN]);
      key(&g, CMD_NONE, 27); }
    { Monster *m = NULL; for (int i = 0; i < g.n_mon; i++) if (g.mon[i].npc == 4) m = &g.mon[i];
      int sl = give(&g, O_POT_SICKNESS, 0, BUC_UNCURSED, 1);
      g.px = m->x + 1; g.py = m->y; g.facing = DIR_W; key(&g, CMD_FWD, 0); CHECK(g.ui_mode == UI_TALK);
      key(&g, CMD_NONE, '2');                                   /* job: mentions found */
      const char *w[12]; uint8_t fr[12]; int n = npc_options(&g, w, fr, 12), pick = -1;
      for (int i = 0; i < n; i++) if (strstr(w[i], "what this is")) pick = i;
      CHECK(pick >= 0); key(&g, CMD_NONE, '1' + pick);
      CHECK(g.ui_mode == UI_PROMPT && g.id_fee == 15);
      key(&g, CMD_NONE, 'a' + sl);
      CHECK(g.ui_mode == UI_TALK && g.gold == 60 && g.oknown[O_POT_SICKNESS] && strstr(g.talk_reply, "sickness"));
      give(&g, O_POT_BOOZE, 0, BUC_UNCURSED, 1);
      key(&g, CMD_NONE, '1' + pick); CHECK(g.ui_mode == UI_PROMPT);
      key(&g, CMD_NONE, 27);   /* Esc at her prompt: back to talking, no charge */
      CHECK(g.ui_mode == UI_TALK && g.gold == 60 && g.id_fee == 0); }
    game_test_map = 1;
    /* searching finds a hidden door next to you */
    game_init(&g, 1); quiet(&g);
    g.flags[17][16] = F_SDOOR; g.tile[17][16] = T_WALL;
    for (int i = 0; i < 60 && g.tile[17][16] == T_WALL; i++) key(&g, CMD_SEARCH, 's');
    CHECK(g.tile[17][16] == T_DOOR_C && msgs_contain(&g, "hidden door"));
    /* locked doors: won't open, kicking breaks them eventually; kicking a wall hurts */
    game_init(&g, 1); quiet(&g); g.px = 15; g.py = 3; g.facing = DIR_W; g.flags[3][14] = F_LOCKED;
    key(&g, CMD_OPEN, 'o'); CHECK(g.tile[3][14] == T_DOOR_C && msgs_contain(&g, "locked"));
    for (int i = 0; i < 40 && g.tile[3][14] == T_DOOR_C; i++) key(&g, CMD_KICK, 'k');
    CHECK(g.tile[3][14] == T_FLOOR && (g.flags[3][14] & F_BROKEN));
    key(&g, CMD_CLOSE, 'c'); CHECK(msgs_contain(&g, "no door"));
    g.facing = DIR_N; { int hp0 = g.hp; key(&g, CMD_KICK, 'k'); CHECK(g.hp < hp0 && msgs_contain(&g, "Ouch")); }
    /* Enter on stairs: down (or up), but items on the stairs are picked up first */
    { game_init(&g, 1); quiet(&g);
      int sx = -1, sy = -1;
      for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) if (g.tile[y][x] == T_DOWN) { sx = x; sy = y; }
      CHECK(sx >= 0);
      g.px = sx; g.py = sy; drop_on(&g, O_DAGGER, sx, sy);
      key(&g, CMD_USE, 13); CHECK(g.dlvl == 1);           /* picked up the dagger */
      key(&g, CMD_USE, 13); CHECK(g.dlvl == 2);           /* then down */
      key(&g, CMD_USE, 13); CHECK(g.dlvl == 1); }         /* arrived on the up stairs: back up */
    /* hit animations: flags for the renderer, cleared by the next input */
    { int hit = 0, hurt = 0;
      for (int seed = 1; seed < 40 && !(hit && hurt); seed++) {
          game_init(&g, (uint64_t)seed);
          for (int i = 0; i < 30 && g.state == STATE_PLAY; i++) {
              key(&g, CMD_FIGHT, 'F');
              if (g.fx_hit) { hit = 1; CHECK(abs(g.fx_hx - g.px) + abs(g.fx_hy - g.py) == 1); }
              if (g.fx_hurt) hurt = 1;
          }
      }
      CHECK(hit && hurt);
      key(&g, CMD_TURN_L, 0); CHECK(!g.fx_hit && !g.fx_hurt); }
    /* --- throwing --- */
    {
        game_init(&g, 5); quiet(&g); g.n_floor = 0; g.xl = 30;      /* XL 30: every throw hits */
        int d = give(&g, O_DAGGER, 0, BUC_UNCURSED, 2);
        put_mon(&g, SP_JACKAL, 15, 14, DIR_S); g.mon[0].hp = 1;
        long t0 = g.turn;
        key(&g, CMD_THROW, 't'); CHECK(g.ui_mode == UI_PROMPT && g.ui_act == ACT_THROW);
        key(&g, CMD_NONE, 'a' + d);
        CHECK(!g.mon[0].alive && msgs_contain(&g, "kill"));
        CHECK(g.inv[d].quan == 1 && g.turn == t0 + 1);
        { int f = floor_top(&g, 15, 14); CHECK(f >= 0 && g.floor[f].type == O_DAGGER); }
        /* nothing in the way: it flies St/2 - weight/40 = 8 squares and lands */
        g.n_mon = 0; g.n_floor = 0;
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + d);
        CHECK(g.inv[d].type < 0 && floor_count(&g, 15, 9) == 1);
        /* a wall stops it on the square before */
        g.n_floor = 0; g.px = 15; g.py = 9; give(&g, O_DAGGER, 0, BUC_UNCURSED, 1);
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + d);
        CHECK(floor_count(&g, 15, 8) == 1 && msgs_contain(&g, "hits the wall"));
        /* worn armour can't be thrown; the prompt stays */
        { int a = -1; for (int i = 0; i < INV_MAX; i++) if (g.inv[i].type >= 0 && OBJ[g.inv[i].type].cls == OC_ARMOR) a = i;
          if (a >= 0 && g.w_arm[SLOT_BODY] == a) { key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + a);
              CHECK(g.inv[a].type >= 0 && msgs_contain(&g, "can't throw")); key(&g, CMD_NONE, 27); } }
        /* a cursed wielded weapon stays in your hand */
        { int w = g.w_wep; if (w >= 0) { g.inv[w].buc = BUC_CURSED; long t1 = g.turn;
          key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + w);
          CHECK(g.inv[w].type >= 0 && g.turn == t1 && msgs_contain(&g, "welded")); g.inv[w].buc = BUC_UNCURSED; } }

        /* potions shatter on what they hit */
        g.px = 15; g.py = 17; g.facing = DIR_N; g.n_floor = 0;
        int p = give(&g, O_POT_SLEEPING, 0, BUC_UNCURSED, 1);
        put_mon(&g, SP_JACKAL, 15, 13, DIR_S); g.mon[0].hp = 3; g.mon[0].hpmax = 3;
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + p);
        CHECK(g.mon[0].alive && g.mon[0].asleep && g.mon[0].sleep_t > 0 && g.oknown[O_POT_SLEEPING] && g.n_floor == 0);
        CHECK(g.helpless == 0);                                       /* too far for the vapours */
        g.n_mon = 0;
        p = give(&g, O_POT_HEALING, 0, BUC_UNCURSED, 1);
        put_mon(&g, SP_JACKAL, 15, 14, DIR_S); g.mon[0].hpmax = 9; g.mon[0].hp = 2;
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + p);
        CHECK(g.mon[0].hp == 9 && msgs_contain(&g, "sound and hale"));
        g.n_mon = 0;
        p = give(&g, O_POT_CONFUSION, 0, BUC_UNCURSED, 1);
        put_mon(&g, SP_JACKAL, 15, 16, DIR_S); g.mon[0].hpmax = 9; g.mon[0].hp = 9;
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + p);
        CHECK(g.mon[0].conf > 0);
        CHECK(g.confused > 0);                                         /* it broke right in front of you */
        { int hp = g.hp, fights = 0; g.confused = 0;
          for (int i = 0; i < 4 && g.mon[0].conf > 1; i++) { key(&g, CMD_WAIT, '.'); fights += g.fx_hurt; }
          CHECK(fights == 0 && g.hp >= hp); }                         /* a confused jackal doesn't bite */
        g.n_mon = 0;
        p = give(&g, O_POT_SICKNESS, 0, BUC_UNCURSED, 1);
        put_mon(&g, SP_JACKAL, 15, 15, DIR_S); g.mon[0].hpmax = 10; g.mon[0].hp = 10;
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + p);
        CHECK(g.mon[0].hp <= 5 && msgs_contain(&g, "ill"));
        /* against a wall right ahead: it breaks beside you and you breathe it in */
        g.n_mon = 0; g.px = 15; g.py = 8; g.facing = DIR_N; g.helpless = 0;
        p = give(&g, O_POT_SLEEPING, 0, BUC_UNCURSED, 1);
        key(&g, CMD_THROW, 't'); key(&g, CMD_NONE, 'a' + p);
        CHECK(msgs_contain(&g, "smashes against the wall") && msgs_contain(&g, "rather tired"));
        CHECK(g.n_floor == 0);
        /* gold and an empty pack */
        for (int i = 0; i < INV_MAX; i++) g.inv[i].type = -1;
        g.w_wep = -1; for (int sl = 0; sl < SLOT_COUNT; sl++) g.w_arm[sl] = -1;
        key(&g, CMD_THROW, 't'); CHECK(g.ui_mode == UI_NONE && msgs_contain(&g, "nothing to throw"));
    }
    /* --- the Esc menu --- */
    {
        game_init(&g, 9); quiet(&g);
        key(&g, CMD_FWD, 0); long t = g.turn; uint64_t sd = g.seed;
        key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_MENU && g.menu_kind == MENU_GAME && g.menu_n == 3);
        key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE && g.turn == t);           /* Esc again closes it */
        key(&g, CMD_NONE, 27); key(&g, CMD_NONE, 'h');
        CHECK(g.ui_mode == UI_MENU && g.menu_kind == MENU_LIST && !strcmp(g.menu_title, "Help") && g.menu_n > 13);
        key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE);
        key(&g, CMD_NONE, 27); key(&g, CMD_NONE, 'n'); CHECK(g.ui_mode == UI_PROMPT && g.ui_act == ACT_NEWGAME);
        key(&g, CMD_NONE, 'n'); CHECK(g.ui_mode == UI_NONE && g.turn == t && g.seed == sd);   /* said no */
        key(&g, CMD_NONE, 27); key(&g, CMD_NONE, 'n'); key(&g, CMD_NONE, 'y');
        CHECK(g.ui_mode == UI_NONE && g.turn == 0 && g.seed != sd && g.state == STATE_PLAY);
        key(&g, CMD_NONE, 27); key(&g, CMD_NONE, 's'); CHECK(g.quit == 1 && g.ui_mode == UI_NONE);
        /* Esc still cancels a prompt instead of opening the menu */
        game_init(&g, 9); key(&g, CMD_EAT, 'e'); CHECK(g.ui_mode == UI_PROMPT);
        key(&g, CMD_NONE, 27); CHECK(g.ui_mode == UI_NONE && msgs_contain(&g, "Never mind"));
    }
    /* --- save and restore --- */
    {
        static Game sv;
        const char *path = "bin/save_test.sav";
        game_test_map = 0; game_init(&g, 77); to_dungeon(&g);
        for (int i = 0; i < 6; i++) game_command(&g, i % 3 ? CMD_FWD : CMD_TURN_R);
        g.gold = 321;
        CHECK(game_save(&g, path) == 0);
        sv = g;                                         /* the game as it was saved */
        uint64_t r = rng_state();
        memset(&h, 0xAB, sizeof h);
        CHECK(game_restore(&h, path) == 0);
        CHECK(rng_state() == r);
        CHECK(h.px == sv.px && h.py == sv.py && h.facing == sv.facing && h.dlvl == sv.dlvl);
        CHECK(h.gold == 321 && h.turn == sv.turn && h.hp == sv.hp && h.seed == sv.seed);
        CHECK(!memcmp(h.tile, sv.tile, sizeof h.tile) && !memcmp(h.saved, sv.saved, sizeof h.saved));
        CHECK(!memcmp(h.inv, sv.inv, sizeof h.inv) && h.n_mon == sv.n_mon);
        CHECK(msgs_contain(&h, "Welcome back"));
        /* the restored game plays on exactly as the saved one would */
        game_command(&sv, CMD_WAIT); uint64_t r1 = rng_state();
        rng_set_state(r); game_command(&h, CMD_WAIT);
        CHECK(rng_state() == r1 && h.turn == sv.turn && h.hp == sv.hp);
        /* a bad file is refused and leaves the game alone */
        FILE *f = fopen(path, "r+b"); if (f) { fputc('X', f); fclose(f); }
        h.gold = 5; CHECK(game_restore(&h, path) == -1 && h.gold == 5);
        CHECK(game_restore(&h, "bin/no_such.sav") == -1);
        /* a dead hero is not restored */
        g.state = STATE_DEAD; CHECK(game_save(&g, path) == 0); CHECK(game_restore(&h, path) == -1);
        remove(path);
        game_test_map = 1;
    }
    printf("%d/%d checks passed\n", checks - fails, checks);
    return fails != 0;
}
