/* core/obj.c - our object table, appearance lists. Numbers chosen for this game; the
   structure follows NetHack's objects.c (see docs/m3-items.md). */
#include "obj.h"
#include "game.h"

#define W(n, clr, wt, pr, dmg, hit, two, mg) { n, OC_WEAPON, clr, wt, pr, dmg, hit, two, mg }
#define A(n, clr, wt, pr, ac, slot, del)     { n, OC_ARMOR,  clr, wt, pr, ac, slot, del, 0 }
#define F(n, clr, wt, pr, nut, del)          { n, OC_FOOD,   clr, wt, pr, nut, del, 0, 1 }
#define P(n, pr)                             { n, OC_POTION, CLR_GREY, 20, pr, 0, 0, 0, 1 }
#define S(n, pr)                             { n, OC_SCROLL, CLR_GREY, 5, pr, 0, 0, 0, 1 }
const ObjType OBJ[O_COUNT] = {
    [O_DAGGER]            = W("dagger",           CLR_GREY,  10, 30, 4, 2, 0, 1),
    [O_SHORT_SWORD]       = W("short sword",      CLR_GREY,  30, 20, 6, 0, 0, 0),
    [O_LONG_SWORD]        = W("long sword",       CLR_GREY,  40, 15, 8, 0, 0, 0),
    [O_MACE]              = W("mace",             CLR_GREY,  30, 15, 6, 0, 0, 0),
    [O_SPEAR]             = W("spear",            CLR_GREY,  30, 15, 6, 0, 0, 0),
    [O_AXE]               = W("axe",              CLR_GREY,  60, 15, 6, 0, 0, 0),
    [O_TWO_HANDED_SWORD]  = W("two-handed sword", CLR_GREY, 150,  8, 12, 0, 1, 0),
    [O_LEATHER_ARMOR]     = A("leather armour",   CLR_BROWN, 150, 30, 2, SLOT_BODY, 1),
    [O_RING_MAIL]         = A("ring mail",        CLR_GREY,  250, 20, 3, SLOT_BODY, 5),
    [O_SCALE_MAIL]        = A("scale mail",       CLR_GREY,  250, 12, 4, SLOT_BODY, 5),
    [O_HELMET]            = A("helmet",           CLR_GREY,   30, 20, 1, SLOT_HELM, 1),
    [O_SMALL_SHIELD]      = A("small shield",     CLR_BROWN,  30, 20, 1, SLOT_SHIELD, 1),
    [O_LEATHER_GLOVES]    = A("pair of leather gloves", CLR_BROWN, 10, 15, 1, SLOT_GLOVES, 1),
    [O_LOW_BOOTS]         = A("pair of low boots", CLR_BROWN, 10, 20, 1, SLOT_BOOTS, 1),
    [O_FOOD_RATION]       = F("food ration",      CLR_BROWN, 20, 40, 800, 5),
    [O_APPLE]             = F("apple",            CLR_RED,    2, 30,  50, 1),
    [O_CARROT]            = F("carrot",           CLR_YELLOW, 2, 30,  50, 1),
    [O_CORPSE]            = { "corpse", OC_FOOD, CLR_BROWN, 0, 0, 0, 0, 0, 0 },
    [O_POT_HEALING]       = P("healing", 30),
    [O_POT_EXTRA_HEALING] = P("extra healing", 15),
    [O_POT_SLEEPING]      = P("sleeping", 12),
    [O_POT_CONFUSION]     = P("confusion", 12),
    [O_POT_BOOZE]         = P("booze", 12),
    [O_POT_FRUIT_JUICE]   = P("fruit juice", 12),
    [O_POT_SICKNESS]      = P("sickness", 12),
    [O_POT_WATER]         = P("water", 20),
    [O_SCR_IDENTIFY]      = S("identify", 45),
    [O_SCR_ENCHANT_WEAPON]= S("enchant weapon", 20),
    [O_SCR_ENCHANT_ARMOR] = S("enchant armour", 20),
    [O_SCR_REMOVE_CURSE]  = S("remove curse", 18),
    [O_SCR_TELEPORT]      = S("teleportation", 15),
    [O_SCR_MAGIC_MAPPING] = S("magic mapping", 12),
    [O_SCR_LIGHT]         = S("light", 20),
    [O_SCR_RETURN]        = S("return", 8),      /* ours: home to Fenwold, leaving a gate back */
    [O_GOLD]              = { "gold piece", OC_GOLD, CLR_YELLOW, 1, 0, 0, 0, 0, 1 },
};

const char *const POT_APPEAR[N_POT_APPEAR] = {
    "ruby", "crimson", "amber", "golden", "murky", "ochre", "azure",
    "inky", "emerald", "mossy", "milky", "smoky", "violet", "plum",
};
const uint8_t POT_APPEAR_CLR[N_POT_APPEAR] = {
    CLR_RED, CLR_RED, CLR_YELLOW, CLR_YELLOW, CLR_BROWN, CLR_BROWN, CLR_BLUE,
    CLR_BLUE, CLR_GREEN, CLR_GREEN, CLR_GREY, CLR_GREY, CLR_MAGENTA, CLR_MAGENTA,
};
/* invented syllables, not taken from any game */
const char *const SCR_LABEL[N_SCR_LABEL] = {
    "ORN TALVEK", "SEDRA KUM", "SARETH AN", "ISKAR DUUN", "MOR VENNA", "KALDE OSS",
    "TIRAN OBU", "ULMEK SAAR", "NOVA RETH", "BRISK HALAM", "EDDA VOR", "QUELL ASTIN",
};

char obj_glyph(int type) {
    static const char G[OC_NCLASS] = { ')', '[', '%', '!', '?', '$' };
    return G[OBJ[type].cls];
}
int obj_bcsign(const Obj *o) { return o->buc == BUC_BLESSED ? 1 : o->buc == BUC_CURSED ? -1 : 0; }
