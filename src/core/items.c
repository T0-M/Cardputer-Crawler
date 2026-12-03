/* core/items.c - objects in play: generation, names, inventory, wielding and wearing,
   hunger and eating, potions, scrolls, identification, and the item prompts and menus.
   Rules follow docs/m3-items.md (NetHack-faithful formulas, clean-room code). */
#include "game_int.h"
#include "monst.h"
#include "rng.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

const char *const ENC_NAME[6] = { "", "Burdened", "Stressed", "Strained", "Overtaxed", "Overloaded" };
const char *const UHS_NAME[5] = { "Satiated", "", "Hungry", "Weak", "Fainting" };
static const char *const CLASS_NAME[OC_NCLASS] = { "Weapons", "Armour", "Comestibles", "Potions", "Scrolls", "Coins" };

int clear_line(const Game *g, int x0, int y0, int x1, int y1);   /* game.c */

/* ---------- generation ---------- */
static int rne3(const Game *g) {               /* rnd.c: rne(3) */
    int lim = g->xl < 15 ? 5 : g->xl / 3, n = 1;
    while (n < lim && !rn2(3)) n++;
    return n;
}
static void blessorcurse(Obj *o, int chance) {
    if (o->buc != BUC_UNCURSED) return;
    if (!rn2(chance)) o->buc = rn2(2) ? BUC_BLESSED : BUC_CURSED;
}
Obj mkobj_type(Game *g, int type) {
    Obj o; memset(&o, 0, sizeof o);
    o.type = (int16_t)type; o.quan = 1; o.age = (int32_t)g->turn; o.corpsenm = -1;
    switch (OBJ[type].cls) {
    case OC_WEAPON:                                 /* mkobj.c: mksobj */
        if (!rn2(11)) { o.spe = (int8_t)rne3(g); o.buc = rn2(2) ? BUC_BLESSED : BUC_UNCURSED; }
        else if (!rn2(10)) { o.buc = BUC_CURSED; o.spe = (int8_t)-rne3(g); }
        else blessorcurse(&o, 10);
        break;
    case OC_ARMOR:
        if (rn2(10) && !rn2(11)) { o.buc = BUC_CURSED; o.spe = (int8_t)-rne3(g); }
        else if (!rn2(10)) { o.buc = rn2(2) ? BUC_BLESSED : BUC_UNCURSED; o.spe = (int8_t)rne3(g); }
        else blessorcurse(&o, 10);
        break;
    case OC_POTION: case OC_SCROLL:
        if (type != O_POT_WATER) blessorcurse(&o, 4);
        break;
    case OC_GOLD: {
        int mul = rnd(30 / (12 - g->dlvl > 2 ? 12 - g->dlvl : 2));
        o.quan = (int16_t)(1 + rnd(g->dlvl + 2) * mul);
        o.bknown = 1;
        break;
    }
    default: break;
    }
    return o;
}
Obj mkobj_random(Game *g) {
    static const int CW[OC_NCLASS] = { 10, 10, 20, 16, 16, 0 };
    int tot = 0, cls = 0;
    for (int c = 0; c < OC_NCLASS; c++) tot += CW[c];
    int r = rn2(tot);
    while (r >= CW[cls]) r -= CW[cls++];
    int sum = 0;
    for (int t = 0; t < O_COUNT; t++) if (OBJ[t].cls == cls) sum += OBJ[t].prob;
    r = rn2(sum);
    for (int t = 0; t < O_COUNT; t++) {
        if (OBJ[t].cls != cls) continue;
        if (r < OBJ[t].prob) return mkobj_type(g, t);
        r -= OBJ[t].prob;
    }
    return mkobj_type(g, O_FOOD_RATION);
}
void place_random_obj(Game *g, int x, int y) {
    Obj o = mkobj_random(g); o.x = (int16_t)x; o.y = (int16_t)y; floor_add(g, &o);
}

/* ---------- names ---------- */
static int type_known(const Game *g, int type) {
    int c = OBJ[type].cls;
    return (c != OC_POTION && c != OC_SCROLL) || g->oknown[type];
}
static int fully_known(const Game *g, const Obj *o) {
    int c = OBJ[o->type].cls;
    if (c == OC_GOLD) return 1;
    if (!type_known(g, o->type) || !o->bknown) return 0;
    return (c != OC_WEAPON && c != OC_ARMOR) || o->known;
}
static void plural(char *w, int len) {          /* last word of the noun */
    size_t n = strlen(w);
    if (n && w[n - 1] == 's') return;
    strncat(w, "s", (size_t)len - n - 1);
}
void obj_name(const Game *g, const Obj *o, char *buf, int len) {
    const ObjType *t = &OBJ[o->type];
    char pre[48] = "", noun[64] = "", post[48] = "";
    int many = o->quan > 1;
    if (o->bknown && t->cls != OC_GOLD)
        strcat(pre, o->buc == BUC_BLESSED ? "blessed " : o->buc == BUC_CURSED ? "cursed " : "uncursed ");
    if (o->eaten) strcat(pre, "partly eaten ");
    switch (t->cls) {
    case OC_WEAPON: case OC_ARMOR:
        if (o->known) { char e[8]; snprintf(e, sizeof e, "%+d ", o->spe); strcat(pre, e); }
        snprintf(noun, sizeof noun, "%s", t->name);
        if (many) plural(noun, sizeof noun);
        break;
    case OC_POTION:
        if (g->oknown[o->type]) { snprintf(noun, sizeof noun, many ? "potions" : "potion"); snprintf(post, sizeof post, " of %s", t->name); }
        else snprintf(noun, sizeof noun, "%s %s", o->type == O_POT_WATER ? "clear" : POT_APPEAR[g->appear[o->type]], many ? "potions" : "potion");
        break;
    case OC_SCROLL:
        snprintf(noun, sizeof noun, many ? "scrolls" : "scroll");
        if (g->oknown[o->type]) snprintf(post, sizeof post, " of %s", t->name);
        else snprintf(post, sizeof post, " labeled %s", SCR_LABEL[g->appear[o->type]]);
        break;
    case OC_FOOD:
        if (o->type == O_CORPSE) snprintf(noun, sizeof noun, "%s corpse", SPECIES[o->corpsenm].name);
        else snprintf(noun, sizeof noun, "%s", t->name);
        if (many) plural(noun, sizeof noun);
        break;
    default:
        snprintf(noun, sizeof noun, many ? "gold pieces" : "gold piece");
        break;
    }
    char body[160];
    snprintf(body, sizeof body, "%s%s%s", pre, noun, post);
    if (many) snprintf(buf, (size_t)len, "%d %s", o->quan, body);
    else snprintf(buf, (size_t)len, "%s %s", strchr("aeiou", body[0]) ? "an" : "a", body);
}
static void inv_name(const Game *g, int slot, char *buf, int len) {
    obj_name(g, &g->inv[slot], buf, len);
    const char *suf = NULL;
    if (slot == g->w_wep) suf = OBJ[g->inv[slot].type].c ? " (weapon in hands)" : " (weapon in hand)";
    for (int s = 0; s < SLOT_COUNT; s++) if (g->w_arm[s] == slot) suf = " (being worn)";
    if (suf) strncat(buf, suf, (size_t)len - strlen(buf) - 1);
}

/* ---------- inventory ---------- */
static int obj_weight(const Obj *o) {
    int w = o->type == O_CORPSE ? SPECIES[o->corpsenm].cwt : OBJ[o->type].weight;
    if (o->eaten && o->type != O_CORPSE && OBJ[o->type].a > 0)    /* eat.c: eaten food weighs less */
        w = w * o->eaten / OBJ[o->type].a;
    return w * o->quan;
}
int inv_weight(const Game *g) {
    int w = (g->gold + 50) / 100;
    for (int i = 0; i < INV_MAX; i++) if (g->inv[i].type >= 0) w += obj_weight(&g->inv[i]);
    return w;
}
int weight_cap(const Game *g) {                 /* hack.c: weight_cap */
    int c = 25 * (acurr_st(g) + g->con) + 50;
    return c > 1000 ? 1000 : c;
}
static int enc_for(const Game *g, int extra) {  /* hack.c: near_capacity */
    int wc = weight_cap(g), wt = inv_weight(g) + extra - wc;
    if (wt <= 0) return 0;
    int cap = wt * 2 / wc + 1;
    return cap > 5 ? 5 : cap;
}
int encumbrance(const Game *g) { return enc_for(g, 0); }

static int mergeable(const Obj *a, const Obj *b) {
    return a->type == b->type && OBJ[a->type].merge && a->type != O_CORPSE && a->spe == b->spe &&
           a->buc == b->buc && a->known == b->known && a->bknown == b->bknown && !a->eaten && !b->eaten;
}
/* puts o in the pack; returns the slot, or -1 if there's no room */
int inv_add(Game *g, const Obj *o) {
    for (int i = 0; i < INV_MAX; i++)
        if (g->inv[i].type >= 0 && mergeable(&g->inv[i], o)) { g->inv[i].quan += o->quan; return i; }
    for (int i = 0; i < INV_MAX; i++)
        if (g->inv[i].type < 0) { g->inv[i] = *o; return i; }
    return -1;
}
static void inv_useup(Game *g, int slot) {      /* one fewer; empties the slot at zero */
    if (--g->inv[slot].quan > 0) return;
    g->inv[slot].type = -1;
    if (g->w_wep == slot) g->w_wep = -1;
    for (int s = 0; s < SLOT_COUNT; s++) if (g->w_arm[s] == slot) g->w_arm[s] = -1;
}
static int worn_slot(const Game *g, int slot) {
    for (int s = 0; s < SLOT_COUNT; s++) if (g->w_arm[s] == slot) return s;
    return -1;
}

/* ---------- combat hooks ---------- */
int wep_damage(const Game *g) {
    if (g->w_wep < 0) return rnd(2);            /* bare hands */
    const Obj *w = &g->inv[g->w_wep];
    if (OBJ[w->type].cls != OC_WEAPON) return rnd(2);
    int d = rnd(OBJ[w->type].a) + w->spe;
    return d < 1 ? 1 : d;
}
int wep_hitbon(const Game *g) {
    if (g->w_wep < 0) return 0;
    const Obj *w = &g->inv[g->w_wep];
    return OBJ[w->type].cls == OC_WEAPON ? OBJ[w->type].b + w->spe : 0;
}
void recalc_ac(Game *g) {                       /* do_wear.c: find_ac */
    int ac = 10;
    for (int s = 0; s < SLOT_COUNT; s++)
        if (g->w_arm[s] >= 0) ac -= OBJ[g->inv[g->w_arm[s]].type].a + g->inv[g->w_arm[s]].spe;
    g->ac = ac;
}

/* ---------- corpses ---------- */
void corpse_drop(Game *g, int sp, int x, int y) {   /* mon.c: corpse_chance, simplified */
    if (rn2(2 + SPECIES[sp].tiny)) return;
    Obj o = mkobj_type(g, O_CORPSE);
    o.corpsenm = (int16_t)sp; o.x = (int16_t)x; o.y = (int16_t)y; o.bknown = 0;
    floor_add(g, &o);
}
void rot_corpses(Game *g) {
    for (int i = g->n_floor - 1; i >= 0; i--)
        if (g->floor[i].type == O_CORPSE && g->turn - g->floor[i].age > 250) {
            if (g->floor[i].x == g->px && g->floor[i].y == g->py) pline(g, "The corpse here rots away.");
            floor_remove(g, i);
        }
    for (int i = 0; i < INV_MAX; i++)
        if (g->inv[i].type == O_CORPSE && g->turn - g->inv[i].age > 250) {
            char nm[MSG_LEN]; obj_name(g, &g->inv[i], nm, sizeof nm);
            pline(g, "Your %s rots away.", nm + 2 + (nm[1] == 'n'));
            g->inv[i].quan = 1; inv_useup(g, i);
        }
}

/* ---------- hunger ---------- */
void newuhs(Game *g, int incr) {                /* eat.c: newuhs */
    int h = g->uhunger;
    int ns = h > 1000 ? UHS_SATIATED : h > 150 ? UHS_NOT_HUNGRY : h > 50 ? UHS_HUNGRY : h > 0 ? UHS_WEAK : UHS_FAINTING;
    if (ns == UHS_FAINTING) {
        int d10 = (h < 0 ? -1 : 1) * ((abs(h) + 5) / 10);
        if (g->helpless == 0 && (g->uhs <= UHS_WEAK || rn2(20 - d10) >= 19)) {
            pline(g, "Hunger overcomes you and you black out.");
            g->helpless = 10 - d10;
        } else if (h < -(100 + 10 * g->con)) {
            g->uhs = ns;
            hero_die(g, "starved to death");
            return;
        }
    }
    if (ns != g->uhs) {
        if (ns == UHS_HUNGRY) pline(g, incr ? "Your stomach growls. You are hungry." : "You feel only hungry now.");
        else if (ns == UHS_WEAK) pline(g, incr ? "You feel weak from hunger." : "You feel a little stronger, but still weak.");
        else if (ns == UHS_NOT_HUNGRY && !incr && g->uhs >= UHS_HUNGRY) pline(g, "You no longer feel hungry.");
        g->uhs = ns;
    }
}
/* returns 1 if the meal must stop (choked, vomited or warned) */
static int choke_check(Game *g, const char *food) {
    if (!g->canchoke) return 0;
    if (g->uhunger >= 2000) {                   /* eat.c: choke */
        if (!rn2(20)) {
            pline(g, "You gag and vomit up your meal.");
            g->uhunger -= 1000; newuhs(g, 0); return 1;
        }
        char k[48]; snprintf(k, sizeof k, "choked on %s", food);
        pline(g, "You choke on your food.");
        hero_die(g, k);
        return 1;
    }
    if (g->uhunger >= 1500) {
        pline(g, "You're stuffed. You stop before you burst.");
        return 1;
    }
    return 0;
}
void lesshungry(Game *g, int n) { g->uhunger += n; newuhs(g, 0); }
void healup(Game *g, int nhp, int nxtra, int curesick) {   /* potion.c: healup */
    g->hp += nhp;
    if (g->hp > g->hpmax) { g->hpmax += nxtra; g->hp = g->hpmax; }
    if (curesick && g->sick) { g->sick = 0; pline(g, "Your stomach settles. The sickness is gone."); }
}
void turn_effects(Game *g) {
    if (g->state != STATE_PLAY) return;
    g->uhunger--;                               /* eat.c: gethungry */
    if ((g->turn & 1) && encumbrance(g) > 1) g->uhunger--;
    newuhs(g, 1);
    if (g->state != STATE_PLAY) return;
    if (g->confused && --g->confused == 0) pline(g, "You feel less confused now.");
    if (g->sick && --g->sick == 0) { hero_die(g, "died of food poisoning"); return; }
    rot_corpses(g);
}

/* ---------- menus and prompts ---------- */
static void menu_start(Game *g, int kind, const char *title) {
    g->ui_mode = UI_MENU; g->menu_kind = kind; g->menu_page = 0; g->menu_n = 0;
    snprintf(g->menu_title, sizeof g->menu_title, "%s", title);
}
static void menu_add(Game *g, char key, const char *text) {
    if (g->menu_n >= MENU_MAX) return;
    g->menu_key[g->menu_n] = key;
    snprintf(g->menu_line[g->menu_n], MSG_LEN, "%s", text);
    g->menu_n++;
}
static void ui_close(Game *g) { g->ui_mode = UI_NONE; g->ui_act = ACT_NONE; }
static int ask_item(Game *g, int act, const char *question);

static int act_accepts(const Game *g, int act, int slot) {
    const Obj *o = &g->inv[slot];
    if (o->type < 0) return 0;
    int c = OBJ[o->type].cls;
    switch (act) {
    case ACT_EAT: return c == OC_FOOD;
    case ACT_QUAFF: return c == OC_POTION;
    case ACT_READ: return c == OC_SCROLL;
    case ACT_WIELD: return c == OC_WEAPON && slot != g->w_wep;
    case ACT_WEAR: return c == OC_ARMOR && worn_slot(g, slot) < 0;
    case ACT_TAKEOFF: return worn_slot(g, slot) >= 0;
    case ACT_DROP: return worn_slot(g, slot) < 0;
    case ACT_IDENTIFY: return !fully_known(g, o);
    case ACT_THROW: return c != OC_GOLD && worn_slot(g, slot) < 0;
    }
    return 0;
}
static const char *act_verb(int act) {
    switch (act) {
    case ACT_EAT: return "eat"; case ACT_QUAFF: return "drink"; case ACT_READ: return "read";
    case ACT_WIELD: return "wield"; case ACT_WEAR: return "wear"; case ACT_TAKEOFF: return "take off";
    case ACT_DROP: return "drop"; case ACT_THROW: return "throw";
    }
    return "use";
}
/* "What do you want to eat? [a-c or ?*]"; returns 0 if nothing fits */
static int ask_item(Game *g, int act, const char *question) {
    char letters[64] = ""; int n = 0;
    if (act == ACT_WIELD) strcat(letters, "- ");
    for (int i = 0; i < INV_MAX; i++) {
        if (!act_accepts(g, act, i)) continue;
        int j = i; while (j + 1 < INV_MAX && act_accepts(g, act, j + 1)) j++;
        char r[8];
        if (j - i >= 2) snprintf(r, sizeof r, "%c-%c", 'a' + i, 'a' + j);
        else if (j > i) snprintf(r, sizeof r, "%c%c", 'a' + i, 'a' + j);
        else snprintf(r, sizeof r, "%c", 'a' + i);
        strcat(letters, r); n += j - i + 1; i = j;
    }
    if (n == 0 && act != ACT_WIELD) return 0;
    g->ui_mode = UI_PROMPT; g->ui_act = act;
    if (letters[0] && letters[strlen(letters) - 1] == ' ') letters[strlen(letters) - 1] = 0;
    snprintf(g->ui_prompt, sizeof g->ui_prompt, "%s [%s or ?*]", question, letters);
    return 1;
}
static void list_for(Game *g, int act, int all) {
    char q[MSG_LEN]; snprintf(q, sizeof q, act == ACT_IDENTIFY ? "Identify which?" : "%c%s what?",
                              act_verb(act)[0] - 32, act_verb(act) + 1);
    menu_start(g, MENU_PICK, q);
    for (int c = 0; c < OC_NCLASS; c++) {
        int head = 0;
        for (int i = 0; i < INV_MAX; i++) {
            if (g->inv[i].type < 0 || OBJ[g->inv[i].type].cls != c) continue;
            if (!all && !act_accepts(g, act, i)) continue;
            if (!head) { menu_add(g, 0, CLASS_NAME[c]); head = 1; }
            char nm[MSG_LEN]; inv_name(g, i, nm, sizeof nm);
            menu_add(g, (char)('a' + i), nm);
        }
    }
}
static void show_inventory(Game *g) {
    char t[MSG_LEN];
    snprintf(t, sizeof t, "Inventory   weight %d/%d", inv_weight(g), weight_cap(g));
    menu_start(g, MENU_LIST, t);
    if (g->gold) { char b[40]; snprintf(b, sizeof b, "%d gold piece%s", g->gold, g->gold == 1 ? "" : "s"); menu_add(g, 0, "Coins"); menu_add(g, '$', b); }
    for (int c = 0; c < OC_NCLASS; c++) {
        int head = 0;
        for (int i = 0; i < INV_MAX; i++) {
            if (g->inv[i].type < 0 || OBJ[g->inv[i].type].cls != c) continue;
            if (!head) { menu_add(g, 0, CLASS_NAME[c]); head = 1; }
            char nm[MSG_LEN]; inv_name(g, i, nm, sizeof nm);
            menu_add(g, (char)('a' + i), nm);
        }
    }
    if (g->menu_n == 0) { ui_close(g); pline(g, "You are empty-handed."); }
}

/* ---------- picking up and dropping ---------- */
static int pickup_one(Game *g, int fi) {        /* returns 1 if picked up */
    Obj o = g->floor[fi];
    char nm[MSG_LEN]; obj_name(g, &o, nm, sizeof nm);
    if (o.type == O_GOLD) {
        g->gold += o.quan; floor_remove(g, fi);
        pline(g, "%s.", nm); return 1;
    }
    if (enc_for(g, obj_weight(&o)) >= 5) { pline(g, "%s is too heavy to lift.", nm); return 0; }
    int slot = inv_add(g, &o);
    if (slot < 0) { pline(g, "You have no room for %s.", nm); return 0; }
    floor_remove(g, fi);
    inv_name(g, slot, nm, sizeof nm);
    pline(g, "%c - %s.", 'a' + slot, nm);
    return 1;
}
static void build_pickup_menu(Game *g) {
    menu_start(g, MENU_PICKUP, "Pick up what?  (letter picks, Esc done)");
    int k = 0;
    for (int i = 0; i < g->n_floor && k < 26; i++) {
        if (g->floor[i].x != g->px || g->floor[i].y != g->py) continue;
        char nm[MSG_LEN]; obj_name(g, &g->floor[i], nm, sizeof nm);
        menu_add(g, (char)('a' + k++), nm);
    }
}
static int floor_nth(const Game *g, int k) {    /* k-th object on the hero's square */
    for (int i = 0; i < g->n_floor; i++)
        if (g->floor[i].x == g->px && g->floor[i].y == g->py && k-- == 0) return i;
    return -1;
}
static int do_drop(Game *g, int slot) {
    Obj *o = &g->inv[slot];
    if (worn_slot(g, slot) >= 0) { pline(g, "You'll have to take that off first."); return 0; }
    if (slot == g->w_wep && o->buc == BUC_CURSED) {
        o->bknown = 1; pline(g, "It is welded to your hand!"); return 0;
    }
    if (slot == g->w_wep) g->w_wep = -1;
    Obj d = *o; d.x = (int16_t)g->px; d.y = (int16_t)g->py;
    o->type = -1;
    floor_add(g, &d);
    char nm[MSG_LEN]; obj_name(g, &d, nm, sizeof nm);
    pline(g, "You drop %s.", nm);
    return 1;
}

/* ---------- wield, wear, take off ---------- */
static int welded(const Game *g) { return g->w_wep >= 0 && g->inv[g->w_wep].buc == BUC_CURSED; }
static int do_wield(Game *g, int slot) {      /* slot -1 = bare hands */
    if (welded(g)) {
        g->inv[g->w_wep].bknown = 1;
        char nm[MSG_LEN]; obj_name(g, &g->inv[g->w_wep], nm, sizeof nm);
        pline(g, "Your %s is welded to your hand!", strchr(nm, ' ') + 1);
        return 0;
    }
    if (slot < 0) {
        if (g->w_wep < 0) { pline(g, "You are already empty-handed."); return 0; }
        g->w_wep = -1; pline(g, "You are empty-handed."); return 1;
    }
    Obj *o = &g->inv[slot];
    if (OBJ[o->type].c && g->w_arm[SLOT_SHIELD] >= 0) { pline(g, "You can't wield a two-handed weapon while wearing a shield."); return 0; }
    g->w_wep = slot;
    char nm[MSG_LEN]; inv_name(g, slot, nm, sizeof nm);
    pline(g, "%c - %s.", 'a' + slot, nm);
    if (o->buc == BUC_CURSED) {
        o->bknown = 1;
        pline(g, "The %s welds itself to your hand!", OBJ[o->type].name);
    }
    return 1;
}
static int do_wear(Game *g, int slot) {
    Obj *o = &g->inv[slot];
    int s = OBJ[o->type].b;
    if (g->w_arm[s] >= 0) { pline(g, "You are already wearing something there."); return 0; }
    if (s == SLOT_SHIELD && g->w_wep >= 0 && OBJ[g->inv[g->w_wep].type].c) {
        pline(g, "You can't wear a shield while wielding a two-handed weapon."); return 0;
    }
    if (s == SLOT_GLOVES && welded(g)) { pline(g, "You can't get gloves over a welded weapon."); return 0; }
    int delay = OBJ[o->type].c;
    if (delay > 1) pline(g, "You start putting it on.");
    if (delay > 1) pass_turns(g, delay - 1, 0);
    if (g->state != STATE_PLAY) return 0;
    g->w_arm[s] = slot;
    o->known = 1;                     /* do_wear.c: the enchantment shows in your AC */
    recalc_ac(g);
    char nm[MSG_LEN]; inv_name(g, slot, nm, sizeof nm);
    pline(g, "%c - %s.", 'a' + slot, nm);
    return 1;
}
static int do_takeoff(Game *g, int slot) {
    Obj *o = &g->inv[slot];
    if (o->buc == BUC_CURSED) {
        o->bknown = 1;
        pline(g, "You can't. It is cursed.");
        return 0;
    }
    int delay = OBJ[o->type].c;
    if (delay > 1) pass_turns(g, delay - 1, 0);
    if (g->state != STATE_PLAY) return 0;
    g->w_arm[worn_slot(g, slot)] = -1;
    recalc_ac(g);
    char nm[MSG_LEN]; obj_name(g, o, nm, sizeof nm);
    pline(g, "You were wearing %s.", nm);
    return 1;
}

/* ---------- eating ---------- */
/* eats one item; from the pack (slot >= 0) or the floor (fi >= 0) */
static void do_eat(Game *g, int slot, int fi) {
    Obj *src = slot >= 0 ? &g->inv[slot] : &g->floor[fi];
    Obj food = *src; food.quan = 1;
    /* take one off the stack */
    if (slot >= 0) inv_useup(g, slot);
    else if (--src->quan == 0) floor_remove(g, fi);
    char nm[MSG_LEN]; obj_name(g, &food, nm, sizeof nm);
    const char *what = nm + 2 + (nm[1] == 'n');           /* without the article */
    int full, req;
    if (food.type == O_CORPSE) {
        const Species *s = &SPECIES[food.corpsenm];
        full = s->cnutrit; req = 3 + (s->cwt >> 6);         /* eat.c: corpse eating time */
        long rotted = (g->turn - food.age) / (10 + rn2(20)); /* eat.c: eatcorpse */
        if (food.buc == BUC_CURSED) rotted += 2; else if (food.buc == BUC_BLESSED) rotted -= 2;
        if (rotted > 5) {
            pline(g, "Ugh! That %s was rotten through.", s->name);
            if (!g->sick) g->sick = rn1(10, 10);
            pline(g, "You feel deathly sick.");
            return;                                          /* used up */
        }
        if (rotted > 3 && rn2(5)) {
            pline(g, "You feel sick.");
            g->hp -= rnd(8);
            if (g->hp <= 0) { hero_die(g, "poisoned by a rotten corpse"); return; }
        }
    } else { full = OBJ[food.type].a; req = OBJ[food.type].b; }
    int left = food.eaten ? food.eaten : full;
    if (food.eaten) { req = req * food.eaten / full; if (req < 1) req = 1; }
    g->canchoke = g->uhs == UHS_SATIATED;
    if (req > 1) pline(g, "You begin eating the %s.", what);
    for (int t = 0; t < req; t++) {
        int bite = left / (req - t);
        left -= bite;
        lesshungry(g, bite);
        if (choke_check(g, what) || g->state != STATE_PLAY) break;
        if (t + 1 == req) break;
        int hp0 = g->hp;
        run_world(g);
        if (g->state != STATE_PLAY) return;
        int threat = g->hp < hp0;
        for (int d = 0; d < 4 && !threat; d++) {
            Monster *m = mon_at(g, g->px + DIR_DX[d], g->py + DIR_DY[d]);
            threat = m && !m->asleep && !m->flee;
        }
        if (threat) break;
    }
    if (g->state != STATE_PLAY) return;
    if (left > 0) {                     /* interrupted: keep what's left */
        food.eaten = (int16_t)left;
        pline(g, "You stop eating the %s.", what);
        if (slot >= 0 && inv_add(g, &food) >= 0) return;
        food.x = (int16_t)g->px; food.y = (int16_t)g->py;
        floor_add(g, &food);
        return;
    }
    pline(g, "You finish eating the %s.", what);
    if (food.type == O_CORPSE) {
        static const char *const TASTE[] = { "It tastes gamey.", "Chewy and bland.", "Not bad, considering." };
        pline(g, "%s", TASTE[food.corpsenm % 3]);
    }
}
static int food_on_floor(const Game *g) {
    for (int i = g->n_floor - 1; i >= 0; i--)
        if (g->floor[i].x == g->px && g->floor[i].y == g->py && OBJ[g->floor[i].type].cls == OC_FOOD) return i;
    return -1;
}

/* ---------- potions ---------- */
static void do_quaff(Game *g, int slot) {
    Obj p = g->inv[slot];
    inv_useup(g, slot);
    int b = obj_bcsign(&p), known = 1;
    switch (p.type) {                                       /* potion.c: peffects */
    case O_POT_HEALING:
        pline(g, "You feel better.");
        healup(g, dice(6 + 2 * b, 4), p.buc != BUC_CURSED, p.buc == BUC_BLESSED);
        break;
    case O_POT_EXTRA_HEALING:
        pline(g, "You feel much better.");
        healup(g, dice(6 + 2 * b, 8), p.buc == BUC_BLESSED ? 5 : p.buc == BUC_UNCURSED ? 2 : 0, p.buc != BUC_CURSED);
        break;
    case O_POT_SLEEPING:
        pline(g, "Your eyelids droop. You fall asleep.");
        g->helpless += rn1(10, 25 - 12 * b);
        break;
    case O_POT_CONFUSION:
        pline(g, g->confused ? "You feel somewhat dizzy." : "The world tilts and swims around you.");
        g->confused += rn1(7, 16 - 8 * b);
        break;
    case O_POT_BOOZE:
        known = 0;
        pline(g, "This burns all the way down!");
        if (p.buc != BUC_BLESSED) g->confused += dice(3, 8);
        healup(g, 1, 0, 0);
        lesshungry(g, 10 * (2 + b));
        if (p.buc == BUC_CURSED) { pline(g, "You pass out."); g->helpless += rnd(15); }
        break;
    case O_POT_FRUIT_JUICE:
        known = 0;
        pline(g, p.buc == BUC_CURSED ? "This tastes sour and spoiled." : "This tastes sweet, like fruit.");
        lesshungry(g, 10 * (2 + b));
        break;
    case O_POT_SICKNESS:
        pline(g, "Yuck! This tastes like poison.");
        if (p.buc == BUC_BLESSED) {
            pline(g, "Luckily it was only a little stale.");
            g->hp -= 1;
        } else {
            int which = rn2(3), loss = rn1(4, 3);
            int *stat = which == 0 ? &g->st : which == 1 ? &g->dx : &g->con;
            *stat -= loss; if (*stat < 3) *stat = 3;
            pline(g, which == 0 ? "You feel weaker." : which == 1 ? "You feel clumsy." : "You feel fragile.");
            g->hp -= rnd(10);
        }
        if (g->hp <= 0) hero_die(g, "killed by a tainted potion");
        break;
    default:   /* water */
        pline(g, "This tastes like water.");
        lesshungry(g, rnd(10));
        break;
    }
    if (known && !g->oknown[p.type]) g->oknown[p.type] = 1;
}

/* ---------- throwing ---------- */
/* one of the stack leaves your hand; dothrow.c: throwit's range, St/2 less weight/40 */
static int do_throw(Game *g, int slot) {
    if (slot == g->w_wep && welded(g)) {
        pline(g, "Your %s is welded to your hand!", OBJ[g->inv[slot].type].name);
        return 0;
    }
    Obj o = g->inv[slot]; o.quan = 1;
    int range = acurr_st(g) / 2 - obj_weight(&o) / 40;
    if (range < 1) range = 1;
    if (range > 10) range = 10;
    char nm[MSG_LEN]; obj_name(g, &o, nm, sizeof nm);
    pline(g, "You throw %s.", nm);
    inv_useup(g, slot);
    throw_obj(g, o, range);
    return 1;
}

/* ---------- scrolls ---------- */
static int random_worn(Game *g) {
    int c[SLOT_COUNT], n = 0;
    for (int s = 0; s < SLOT_COUNT; s++) if (g->w_arm[s] >= 0) c[n++] = g->w_arm[s];
    return n ? c[rn2(n)] : -1;
}
static void do_read(Game *g, int slot) {
    Obj sc = g->inv[slot];
    inv_useup(g, slot);
    int known = 1;
    pline(g, "As you read the scroll, it crumbles to dust.");
    switch (sc.type) {                                      /* read.c: seffects */
    case O_SCR_IDENTIFY: {
        g->oknown[sc.type] = 1;
        pline(g, "This is a scroll of identify.");
        int cval = 1;
        if (sc.buc == BUC_BLESSED || (sc.buc == BUC_UNCURSED && !rn2(5))) cval = rn2(5);
        int unk = 0;
        for (int i = 0; i < INV_MAX; i++) unk += act_accepts(g, ACT_IDENTIFY, i);
        if (!unk) { pline(g, "You already know everything you carry."); break; }
        if (cval == 0 || cval >= unk) {
            for (int i = 0; i < INV_MAX; i++) if (act_accepts(g, ACT_IDENTIFY, i)) {
                Obj *o = &g->inv[i]; g->oknown[o->type] = 1; o->known = o->bknown = 1;
                char nm[MSG_LEN]; inv_name(g, i, nm, sizeof nm); pline(g, "%c - %s.", 'a' + i, nm);
            }
            break;
        }
        g->ui_count = cval;
        ask_item(g, ACT_IDENTIFY, "What would you like to identify first?");
        return;
    }
    case O_SCR_ENCHANT_WEAPON: {                            /* read.c, wield.c: chwepon */
        if (g->w_wep < 0) { known = 0; pline(g, "Your fingers tingle for a moment."); break; }
        Obj *w = &g->inv[g->w_wep];
        int amt = sc.buc == BUC_CURSED ? -1 : w->spe >= 9 ? !rn2(w->spe) : sc.buc == BUC_BLESSED ? rnd(3 - w->spe / 3) : 1;
        if (((w->spe > 5 && amt >= 0) || (w->spe < -5 && amt < 0)) && rn2(3)) {
            pline(g, "Your %s flares brightly and is gone!", OBJ[w->type].name);
            g->inv[g->w_wep].quan = 1; inv_useup(g, g->w_wep);
            break;
        }
        if (amt == 0) { pline(g, "Your %s shivers, but nothing changes.", OBJ[w->type].name); break; }
        pline(g, "Your %s glows %s for a %s.", OBJ[w->type].name, amt < 0 ? "black" : "blue", amt > 1 ? "while" : "moment");
        w->spe = (int8_t)(w->spe + amt);
        if (amt > 0 && w->buc == BUC_CURSED) w->buc = BUC_UNCURSED;
        break;
    }
    case O_SCR_ENCHANT_ARMOR: {
        int a = random_worn(g);
        if (a < 0) { known = 0; pline(g, "Your skin prickles for a moment."); break; }
        Obj *o = &g->inv[a];
        int s = sc.buc == BUC_CURSED ? -1 : o->spe >= 9 ? (rn2(o->spe) == 0) : sc.buc == BUC_BLESSED ? rnd(3 - o->spe / 3) : 1;
        if (s >= 0 && o->spe > 3 && rn2(o->spe)) {
            pline(g, "Your %s glows violently and crumbles away!", OBJ[o->type].name);
            g->inv[a].quan = 1; inv_useup(g, a);
            recalc_ac(g);
            break;
        }
        pline(g, "Your %s glows %s for a %s.", OBJ[o->type].name, s < 0 ? "black" : "silver", s > 1 ? "while" : "moment");
        o->spe = (int8_t)(o->spe + s);
        if (s > 0 && o->buc == BUC_CURSED) o->buc = BUC_UNCURSED;
        if (sc.buc == BUC_BLESSED && o->buc == BUC_UNCURSED) o->buc = BUC_BLESSED;
        if (sc.buc == BUC_CURSED) o->buc = BUC_CURSED;
        recalc_ac(g);
        break;
    }
    case O_SCR_REMOVE_CURSE:
        known = 0;
        if (sc.buc == BUC_CURSED) { pline(g, "You feel watched, briefly."); break; }
        pline(g, "A gentle warmth passes over you.");
        for (int i = 0; i < INV_MAX; i++) {
            if (g->inv[i].type < 0 || g->inv[i].buc != BUC_CURSED) continue;
            if (sc.buc == BUC_BLESSED || i == g->w_wep || worn_slot(g, i) >= 0) g->inv[i].buc = BUC_UNCURSED;
        }
        break;
    case O_SCR_TELEPORT: {
        for (int tries = 0; tries < 500; tries++) {
            int x = rn2(MAP_W), y = rn2(MAP_H);
            char t = g->tile[y][x];
            if (t == T_WALL || t == T_DOOR_C || mon_at(g, x, y) || (x == g->px && y == g->py)) continue;
            g->px = x; g->py = y;
            break;
        }
        pline(g, "The world blurs, and you are somewhere else.");
        break;
    }
    case O_SCR_MAGIC_MAPPING:
        for (int y = 0; y < MAP_H; y++) for (int x = 0; x < MAP_W; x++) {
            if (g->tile[y][x] != T_WALL) { g->seen[y][x] = 1; continue; }
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
                if (game_tile(g, x + dx, y + dy) != T_WALL) g->seen[y][x] = 1;
        }
        pline(g, "The shape of this level forms in your mind.");
        break;
    case O_SCR_RETURN:
        read_return(g);
        break;
    default: {  /* light */
        int on = sc.buc != BUC_CURSED;
        for (int y = g->py - 5; y <= g->py + 5; y++) for (int x = g->px - 5; x <= g->px + 5; x++) {
            if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) continue;
            if ((x - g->px) * (x - g->px) + (y - g->py) * (y - g->py) > 25) continue;
            if (!clear_line(g, g->px, g->py, x, y)) continue;
            g->lit[y][x] = (uint8_t)on;
        }
        pline(g, on ? "Light floods the area around you." : "Darkness gathers around you.");
        break;
    }
    }
    if (known) g->oknown[sc.type] = 1;
}

/* ---------- commands ---------- */
void identify_prompt(Game *g, int fee) {
    g->id_fee = fee; g->ui_count = 1;
    ask_item(g, ACT_IDENTIFY, "What should she look at?");
}
int unknown_items(const Game *g) {
    int n = 0;
    for (int i = 0; i < INV_MAX; i++) n += act_accepts(g, ACT_IDENTIFY, i);
    return n;
}
void items_init(Game *g) {
    int ap[N_POT_APPEAR], sl[N_SCR_LABEL];
    for (int i = 0; i < N_POT_APPEAR; i++) ap[i] = i;
    for (int i = 0; i < N_SCR_LABEL; i++) sl[i] = i;
    for (int i = N_POT_APPEAR - 1; i > 0; i--) { int j = rn2(i + 1), t = ap[i]; ap[i] = ap[j]; ap[j] = t; }
    for (int i = N_SCR_LABEL - 1; i > 0; i--) { int j = rn2(i + 1), t = sl[i]; sl[i] = sl[j]; sl[j] = t; }
    for (int t = O_POT_FIRST; t <= O_POT_SHUFFLED_LAST; t++) g->appear[t] = (uint8_t)ap[t - O_POT_FIRST];
    for (int t = O_SCR_FIRST; t <= O_SCR_LAST; t++) g->appear[t] = (uint8_t)sl[t - O_SCR_FIRST];
    g->oknown[O_POT_WATER] = 1;
    for (int i = 0; i < INV_MAX; i++) g->inv[i].type = -1;
    g->w_wep = -1;
    for (int s = 0; s < SLOT_COUNT; s++) g->w_arm[s] = -1;
    /* starting kit, all known */
    static const struct { int type, spe, quan; } KIT[] = {
        { O_LONG_SWORD, 1, 1 }, { O_DAGGER, 0, 1 }, { O_RING_MAIL, 0, 1 }, { O_HELMET, 0, 1 }, { O_FOOD_RATION, 0, 2 },
    };
    for (size_t k = 0; k < sizeof KIT / sizeof KIT[0]; k++) {
        Obj o; memset(&o, 0, sizeof o);
        o.type = (int16_t)KIT[k].type; o.spe = (int8_t)KIT[k].spe; o.quan = (int16_t)KIT[k].quan;
        o.known = o.bknown = 1; o.corpsenm = -1;
        g->inv[k] = o;
    }
    g->w_wep = 0; g->w_arm[SLOT_BODY] = 2; g->w_arm[SLOT_HELM] = 3;
    recalc_ac(g);
}

/* ---------- the Esc menu ---------- */
void game_menu(Game *g) {
    menu_start(g, MENU_GAME, "Menu");
    menu_add(g, 'n', "New game (this one is lost)");
    menu_add(g, 's', "Save and quit (pick up here next time)");
    menu_add(g, 'h', "Help: the keys");
}
static void show_help(Game *g) {
    static const char *const H[] = {
        "\tMoving",
        "Fn+F / Fn+X   forward / back",
        "Fn+Z / Fn+C   turn left / right",
        "Fn+B / Fn+N   strafe left / right",
        "Enter         pick up, stairs, talk, open door",
        "\tFighting and looking",
        "walk into it or F: fight    t: throw    k: kick",
        ";: look ahead    :: look here    s: search",
        "\tItems",
        ",: pick up    d: drop    i: inventory",
        "e: eat    q: drink    r: read    \\: discoveries",
        "w: wield    W: wear    T: take off",
        "\tEverything else",
        "o / c: open / close door    < >: stairs    .: rest",
        "Tab: minimap    M: map    h: messages",
        "O: creatures as tiles or letters",
        "Esc: this menu    S: save and quit",
    };
    menu_start(g, MENU_LIST, "Help");
    for (size_t i = 0; i < sizeof H / sizeof H[0]; i++) {
        if (H[i][0] == '\t') {             /* a heading starts a new page rather than end one */
            int left = MENU_PER - g->menu_n % MENU_PER;
            if (left < 3 && left < MENU_PER) while (g->menu_n % MENU_PER) menu_add(g, 0, "");
            else if (g->menu_n % MENU_PER) menu_add(g, 0, "");
            menu_add(g, 0, H[i] + 1);
        }
        else { char b[MSG_LEN]; snprintf(b, sizeof b, "  %s", H[i]); menu_add(g, 0, b); }
    }
}

static void ask_or_say(Game *g, int act, const char *q, const char *none) {
    if (!ask_item(g, act, q)) pline(g, "%s", none);
}

void items_command(Game *g, int cmd) {
    switch (cmd) {
    case CMD_INV: show_inventory(g); break;
    case CMD_PICKUP: {
        int n = floor_count(g, g->px, g->py);
        if (n == 0) { pline(g, "There is nothing here to pick up."); break; }
        if (n == 1) { if (pickup_one(g, floor_top(g, g->px, g->py))) run_world(g); break; }
        g->ui_count = 0;
        build_pickup_menu(g);
        break;
    }
    case CMD_DROP:    ask_or_say(g, ACT_DROP, "What do you want to drop?", "You don't carry anything."); break;
    case CMD_EAT: {
        int fi = food_on_floor(g);
        if (fi >= 0) {
            char nm[MSG_LEN]; obj_name(g, &g->floor[fi], nm, sizeof nm);
            g->ui_mode = UI_PROMPT; g->ui_act = ACT_EAT_FLOOR; g->ui_count = fi;
            snprintf(g->ui_prompt, sizeof g->ui_prompt, "There is %s here; eat it? [ynq]", nm);
            break;
        }
        ask_or_say(g, ACT_EAT, "What do you want to eat?", "You have nothing to eat.");
        break;
    }
    case CMD_QUAFF:   ask_or_say(g, ACT_QUAFF, "What do you want to drink?", "You have nothing to drink."); break;
    case CMD_THROW:   ask_or_say(g, ACT_THROW, "What do you want to throw?", "You have nothing to throw."); break;
    case CMD_READ:    ask_or_say(g, ACT_READ, "What do you want to read?", "You have nothing to read."); break;
    case CMD_WIELD:   ask_item(g, ACT_WIELD, "What do you want to wield?"); break;
    case CMD_WEAR:    ask_or_say(g, ACT_WEAR, "What do you want to wear?", "You have nothing else to wear."); break;
    case CMD_TAKEOFF: {
        int n = 0, only = -1;
        for (int s = 0; s < SLOT_COUNT; s++) if (g->w_arm[s] >= 0) { n++; only = g->w_arm[s]; }
        if (n == 0) pline(g, "You are not wearing any armour.");
        else if (n == 1) { if (do_takeoff(g, only)) run_world(g); }
        else ask_item(g, ACT_TAKEOFF, "What do you want to take off?");
        break;
    }
    case CMD_LOOKHERE: {
        int n = floor_count(g, g->px, g->py);
        if (n == 0) { pline(g, "There is nothing here."); break; }
        if (n == 1) { char nm[MSG_LEN]; obj_name(g, &g->floor[floor_top(g, g->px, g->py)], nm, sizeof nm); pline(g, "You see here %s.", nm); break; }
        menu_start(g, MENU_LIST, "Things that are here:");
        for (int i = 0; i < g->n_floor; i++)
            if (g->floor[i].x == g->px && g->floor[i].y == g->py) {
                char nm[MSG_LEN]; obj_name(g, &g->floor[i], nm, sizeof nm); menu_add(g, 0, nm);
            }
        break;
    }
    case CMD_DISCO:
        menu_start(g, MENU_LIST, "Discoveries");
        for (int t = 0; t < O_COUNT; t++) {
            if (!g->oknown[t] || t == O_POT_WATER) continue;
            char b[MSG_LEN];
            if (OBJ[t].cls == OC_POTION) snprintf(b, sizeof b, "potion of %s (%s)", OBJ[t].name, POT_APPEAR[g->appear[t]]);
            else snprintf(b, sizeof b, "scroll of %s (%s)", OBJ[t].name, SCR_LABEL[g->appear[t]]);
            menu_add(g, 0, b);
        }
        if (g->menu_n == 0) { ui_close(g); pline(g, "You haven't discovered anything yet."); }
        break;
    }
}

/* the chosen item for the pending action; returns 1 if the turn was used */
static int apply_act(Game *g, int act, int slot) {
    switch (act) {
    case ACT_EAT: do_eat(g, slot, -1); return 0;        /* do_eat spends its own turns */
    case ACT_QUAFF: do_quaff(g, slot); return 1;
    case ACT_READ: do_read(g, slot); return 1;
    case ACT_WIELD: return do_wield(g, slot);
    case ACT_WEAR: return do_wear(g, slot);
    case ACT_TAKEOFF: return do_takeoff(g, slot);
    case ACT_DROP: return do_drop(g, slot);
    case ACT_THROW: return do_throw(g, slot);
    case ACT_IDENTIFY: {
        Obj *o = &g->inv[slot];
        g->oknown[o->type] = 1; o->known = o->bknown = 1;
        char nm[MSG_LEN]; inv_name(g, slot, nm, sizeof nm);
        if (g->id_fee) {                             /* Old Wenna names it and takes her fee */
            g->gold -= g->id_fee; g->id_fee = 0;
            char r[256]; snprintf(r, sizeof r, "She turns it over in her hands. \"That's %s.\" (%c)", nm, 'a' + slot);
            talk_resume(g, r);
            return 0;
        }
        pline(g, "%c - %s.", 'a' + slot, nm);
        if (--g->ui_count > 0) {
            int left = 0;
            for (int i = 0; i < INV_MAX; i++) left += act_accepts(g, ACT_IDENTIFY, i);
            if (left) { ask_item(g, ACT_IDENTIFY, "What would you like to identify next?"); return -1; }
        }
        return 0;
    }
    }
    return 0;
}

static void chose(Game *g, int act, int slot) {
    ui_close(g);
    int r = apply_act(g, act, slot);
    if (r == 1 && g->state == STATE_PLAY && g->ui_mode == UI_NONE) run_world(g);
    else if (r == 1 && g->state == STATE_PLAY && act == ACT_READ) {
        /* identify left a prompt open; the reading still took the turn */
        int mode = g->ui_mode; g->ui_mode = UI_NONE; run_world(g);
        if (g->state == STATE_PLAY) g->ui_mode = mode; else ui_close(g);
    }
}

void items_ui_key(Game *g, int ch) {
    if (g->ui_mode == UI_PROMPT) {
        int act = g->ui_act;
        if (act == ACT_NEWGAME) {
            ui_close(g);
            if (ch == 'y') { game_new(g); pline(g, "You begin again."); }
            else pline(g, "Never mind.");
            return;
        }
        if (act == ACT_EAT_FLOOR) {
            int fi = g->ui_count;
            if (ch == 'y') { ui_close(g); do_eat(g, -1, fi); }
            else if (ch == 'n') { ui_close(g); ask_or_say(g, ACT_EAT, "What do you want to eat?", "You have nothing else to eat."); }
            else { ui_close(g); pline(g, "Never mind."); }
            return;
        }
        if (ch == 27 && g->id_fee) { ui_close(g); g->id_fee = 0; talk_resume(g, "\"Changed your mind? Suit yourself.\""); return; }
        if (ch == 27) { ui_close(g); pline(g, "Never mind."); return; }
        if (ch == '?' || ch == '*') { list_for(g, act, ch == '*'); g->ui_act = act; return; }
        if (act == ACT_WIELD && ch == '-') { ui_close(g); if (do_wield(g, -1)) run_world(g); return; }
        if (ch >= 'a' && ch <= 'z') {
            int slot = ch - 'a';
            if (g->inv[slot].type < 0) { pline(g, "You don't have that object."); return; }
            if (!act_accepts(g, act, slot)) {
                if (act == ACT_DROP) { pline(g, "You'll have to take that off first."); return; }
                char nm[MSG_LEN]; obj_name(g, &g->inv[slot], nm, sizeof nm);
                pline(g, "You can't %s %s.", act_verb(act), nm);
                return;                                  /* the prompt stays */
            }
            chose(g, act, slot);
        }
        return;
    }
    /* menus */
    int per = MENU_PER, pages = (g->menu_n + per - 1) / per;
    if (ch == ' ' || ch == '>') { if (g->menu_page + 1 < pages) g->menu_page++; else if (ch == ' ') goto close; return; }
    if (ch == '<') { if (g->menu_page > 0) g->menu_page--; return; }
    if (g->menu_kind == MENU_PICKUP && ch >= 'a' && ch <= 'z') {
        int fi = floor_nth(g, ch - 'a');
        if (fi < 0) return;
        if (pickup_one(g, fi)) g->ui_count++;
        if (floor_count(g, g->px, g->py) == 0) goto close;
        build_pickup_menu(g);
        return;
    }
    if (g->menu_kind == MENU_GAME) {
        if (ch == 'n') {
            g->ui_mode = UI_PROMPT; g->ui_act = ACT_NEWGAME;
            snprintf(g->ui_prompt, sizeof g->ui_prompt, "Start a new game? This one will be lost. [yn]");
        }
        else if (ch == 's') { ui_close(g); g->quit = 1; }
        else if (ch == 'h') show_help(g);
        else if (ch == 27 || ch == 13) ui_close(g);
        return;
    }
    if (g->menu_kind == MENU_PICK && ch >= 'a' && ch <= 'z') {
        int slot = ch - 'a';
        for (int i = 0; i < g->menu_n; i++)
            if (g->menu_key[i] == ch && act_accepts(g, g->ui_act, slot)) { chose(g, g->ui_act, slot); return; }
        return;
    }
    if (ch != 27 && ch != 13 && g->menu_kind != MENU_LIST) return;
close:
    if (g->menu_kind == MENU_PICKUP && g->ui_count > 0) { ui_close(g); run_world(g); return; }
    if (g->menu_kind == MENU_PICK && ch == 27 && g->id_fee) { ui_close(g); g->id_fee = 0; talk_resume(g, "\"Changed your mind? Suit yourself.\""); return; }
    if (g->menu_kind == MENU_PICK && ch == 27) pline(g, "Never mind.");
    ui_close(g);
}
