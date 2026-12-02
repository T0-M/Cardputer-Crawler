/* core/obj.h - object types (our own table) and object instances. See docs/m3-items.md. */
#ifndef OBJ_H
#define OBJ_H
#include <stdint.h>

enum { OC_WEAPON, OC_ARMOR, OC_FOOD, OC_POTION, OC_SCROLL, OC_GOLD, OC_NCLASS };
enum { SLOT_BODY, SLOT_HELM, SLOT_SHIELD, SLOT_GLOVES, SLOT_BOOTS, SLOT_COUNT };

enum {
    /* weapons */
    O_DAGGER, O_SHORT_SWORD, O_LONG_SWORD, O_MACE, O_SPEAR, O_AXE, O_TWO_HANDED_SWORD,
    /* armour */
    O_LEATHER_ARMOR, O_RING_MAIL, O_SCALE_MAIL, O_HELMET, O_SMALL_SHIELD, O_LEATHER_GLOVES, O_LOW_BOOTS,
    /* food */
    O_FOOD_RATION, O_APPLE, O_CARROT, O_CORPSE,
    /* potions: P_FIRST..P_LAST have shuffled appearances; water is always "clear" */
    O_POT_HEALING, O_POT_EXTRA_HEALING, O_POT_SLEEPING, O_POT_CONFUSION, O_POT_BOOZE,
    O_POT_FRUIT_JUICE, O_POT_SICKNESS, O_POT_WATER,
    /* scrolls */
    O_SCR_IDENTIFY, O_SCR_ENCHANT_WEAPON, O_SCR_ENCHANT_ARMOR, O_SCR_REMOVE_CURSE,
    O_SCR_TELEPORT, O_SCR_MAGIC_MAPPING, O_SCR_LIGHT, O_SCR_RETURN,
    O_GOLD,
    O_COUNT
};
#define O_POT_FIRST O_POT_HEALING
#define O_POT_SHUFFLED_LAST O_POT_SICKNESS
#define O_SCR_FIRST O_SCR_IDENTIFY
#define O_SCR_LAST O_SCR_RETURN

typedef struct {
    const char *name;     /* "long sword", "healing" (potions/scrolls: the type name only) */
    uint8_t cls, colour;
    int16_t weight, prob; /* prob: generation weight within the class */
    int16_t a, b, c;      /* weapon: damage die, to-hit bonus, two-handed
                             armour: base AC, slot, delay
                             food:   nutrition, delay */
    uint8_t merge;
} ObjType;
extern const ObjType OBJ[O_COUNT];

enum { BUC_UNCURSED, BUC_BLESSED, BUC_CURSED };

typedef struct {
    int16_t type;         /* -1 = empty slot */
    int16_t quan;
    int8_t spe;           /* enchantment */
    uint8_t buc, known, bknown;  /* known: enchantment known; bknown: curse state known */
    int16_t corpsenm;     /* species of a corpse */
    int16_t eaten;        /* nutrition left in a partly eaten item, 0 = whole */
    int32_t age;          /* turn it was made (corpses rot) */
    int16_t x, y;         /* on the floor */
} Obj;

#define N_POT_APPEAR 14
#define N_SCR_LABEL 12
extern const char *const POT_APPEAR[N_POT_APPEAR];
extern const uint8_t POT_APPEAR_CLR[N_POT_APPEAR];
extern const char *const SCR_LABEL[N_SCR_LABEL];

char obj_glyph(int type);
int  obj_bcsign(const Obj *o);    /* +1 blessed, 0 uncursed, -1 cursed */
#endif
