/* tests/test_core.c - unit tests: movement, doors, alerts, formulas, speed system,
   combat, death and restart, messages, determinism. */
#include "../src/core/game.h"
#include "../src/core/monst.h"
#include "../src/core/rng.h"
#include <stdio.h>
#include <string.h>
static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static Game g, h;
static void quiet(Game *x) { x->n_mon = 0; }   /* remove monsters for pure movement tests */
static void put_mon(Game *x, int sp, int mx, int my, int facing) {
    Monster *m = &x->mon[x->n_mon++]; memset(m, 0, sizeof *m);
    m->sp = sp; m->x = mx; m->y = my; m->alive = 1; m->facing = facing; m->hp = m->hpmax = 3; m->movement = 0;
}
static int msgs_contain(const Game *x, const char *s) {
    for (int i = 0; i < x->n_msgs; i++) if (strstr(x->msgs[i], s)) return 1;
    return 0;
}
int main(void) {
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
    game_command(&g, CMD_OPEN); CHECK(g.tile[3][14] == T_DOOR_O);
    game_command(&g, CMD_FWD); CHECK(g.px == 14);
    game_command(&g, CMD_BACK); game_command(&g, CMD_CLOSE); CHECK(g.tile[3][14] == T_DOOR_C);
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
    { Thing t; CHECK(game_thing_at(&g, 15, 16, &t) && t.glyph == '%'); }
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
    printf("%d/%d checks passed\n", checks - fails, checks);
    return fails != 0;
}
