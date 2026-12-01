# Milestone 3: items, inventory, hunger and identification

Clean-room design note. It describes how NetHack 3.6.7 handles these systems, in our own words with file and function names, then our adaptation. No NetHack code, tables or distinctive text is copied. Item names are generic English. Potion appearances, scroll labels and all messages are our own.

## 1. Objects

**NetHack.** Every object is an instance of an object type from one big table (`objects.c`, the `objclass` struct in `objclass.h`). The type holds class, weight, cost, probability, and class-specific numbers: weapon damage dice and to-hit bonus, armour AC and wear delay, food nutrition and eating delay. The instance (`struct obj`) holds quantity, enchantment (`spe`), blessed/cursed state, what the player knows (`known` for enchantment, `bknown` for curse state, `dknown`), corpse species (`corpsenm`), creation time (`age`) and partial eating (`oeaten`).

`mkobj.c: mksobj` sets up a random instance:
- Weapons are 1 in 11 positive (`spe = rne(3)`, blessed half the time). Otherwise 1 in 10 are cursed with `spe = -rne(3)`. Otherwise `blessorcurse(10)`. Daggers and other missiles come in stacks of 6–11.
- Armour is the mirror image: about 1 in 11 cursed and negative, then 1 in 10 positive (blessed half the time), otherwise `blessorcurse(10)`.
- Potions and scrolls use `blessorcurse(4)`: 1 in 4 are not uncursed, split evenly between blessed and cursed.
- `rne(3)` returns 1, then keeps adding 1 with a 1-in-3 chance, up to 5 below experience level 15.
- Gold: `mkgold` gives `1 + rnd(difficulty + 2) * rnd(30 / max(12 - depth, 2))`.

**Ours.** `src/core/obj.c` holds our own table of 30 types: weapons, armour, food, potions, scrolls, gold and corpses. Each type has a glyph, colour, weight, generation weight and class data. Random generation follows the rules above. Class weights (weapons 10, armour 10, food 20, potions 16, scrolls 16) follow the shape of NetHack's `mkobjprobs`, rescaled to the classes we have.

## 2. Inventory

**NetHack.** `invent.c` keeps a linked list with letters a–z and A–Z. A picked-up object merges into a matching stack (`mergable()`: same type, enchantment, curse state, knowledge flags; not partly eaten). If it doesn't merge, it gets the first free letter. Gold is a separate counter in our version (NetHack 3.6 carries gold as an object, but counts it the same way).

**Ours.** 26 letters (a–z), fixed slots, so a letter never moves while you carry the item. Merging uses the same rules. Corpses never merge. Menus page at 13 lines.

### Weight and encumbrance (`hack.c: weight_cap`, `near_capacity`, `allmain.c`)
- Carrying capacity is `25 * (St + Con) + 50`, capped at 1000.
- Excess is `inventory weight - capacity`. Gold weighs `(n + 50) / 100`.
- Encumbrance level is 0 (unencumbered) when the excess is ≤ 0. Otherwise it is `min(5, excess * 2 / capacity + 1)`: Burdened, Stressed, Strained, Overtaxed, Overloaded.
- Each turn the hero's movement is cut by 1/4, 1/2, 3/4 or 7/8 at levels 1–4. At Overloaded you can't move.
- Stressed or worse burns one extra nutrition on odd turns.
- **Ours:** the same. Picking up an object that would leave you Overloaded is refused.

## 3. Wielding and wearing

**NetHack.** `wield.c` and `do_wear.c`:
- A cursed weapon welds to your hands when you wield it, and the curse becomes known.
- A two-handed weapon can't be used with a shield.
- Armour slots are body, cloak, helmet, shield, gloves and boots.
- Putting armour on or taking it off takes its delay in turns (`oc_delay`). Cursed armour can't be removed, which reveals the curse.
- AC is 10 minus the sum of each worn piece's base AC plus its enchantment (`find_ac`).

**Ours.**
- Five slots: body, helmet, shield, gloves and boots. Cloaks come later.
- Delays are spent as uninterrupted turns, so monsters do act during them.
- Base weapon damage is the small-monster die (`oc_wsdam`). Large monsters arrive with dungeon generation.
- Bare hands do 1d2.
- Enchantment adds to to-hit and to damage.

## 4. Hunger (`eat.c`)

- You start at 900 nutrition (`u_init`). `gethungry` takes 1 each turn, plus the encumbrance cost above.
- Status (`newuhs`) is based on nutrition:

  | Nutrition | Status |
  |---|---|
  | more than 1000 | Satiated |
  | 151–1000 | not hungry |
  | 51–150 | Hungry |
  | 1–50 | Weak |
  | 0 or less | Fainting |

- Weak costs 1 point of Strength until you eat.
- While Fainting you may faint. If you were already Weak, or with a 1-in-20 chance (better odds the further below zero you go), you lose `10 - nutrition/10` turns, during which monsters act.
- You starve below `-(100 + 10 * Con)`.
- **Eating** (`eatfood`, `start_eating`): food takes its delay in turns. A corpse takes `3 + (corpse weight >> 6)` turns. Nutrition arrives bit by bit, so an interrupted meal leaves a partly eaten item that remembers the nutrition still in it.
- **Choking** (`lesshungry`, `choke`): if you started the meal Satiated and go past 2000, you choke and die. There is a 1-in-20 chance you vomit instead and lose 1000 nutrition. NetHack warns at 1500 and asks whether to continue. **Ours:** at 1500 we stop the meal with a warning instead of asking.
- **Corpses** (`eatcorpse`):
  - Rot is `(now - age) / (10 + rn2(20))`, +2 if cursed, -2 if blessed.
  - Rot over 5 is tainted: fatal food poisoning in 10–19 turns unless cured.
  - Rot over 3 (4 in 5), or over 5 when not tainted, makes you mildly ill for `rnd(8)` damage.
  - Corpses rot away about 250 turns after death (`mkobj.c: start_corpse_timeout`, `ROT_AGE`).
- **Leaving corpses** (`mon.c: corpse_chance`): big monsters always leave one. Others leave one with a 1 in `2 + (rare) + (very small)` chance. **Ours:** 1 in 2, or 1 in 3 for very small species.

Corpse weight and nutrition are our own numbers, in `monst.c`.

## 5. Identification

**NetHack.**
- `o_init.c: shuffle_all` deals out appearances (potion colours, scroll labels and so on) randomly at the start of each game.
- A type becomes known (`makeknown` / `discover_object`) when its effect is obvious. Otherwise the player can `#name` the type.
- Weapon and armour enchantment and curse state are learned per object: by using the item, by a curse revealing itself, or with a scroll of identify.
- `\` lists discoveries.

**Ours.**
- Each game shuffles 14 potion appearances (colour words) and 12 scroll labels (invented syllables), all our own.
- Water always looks "clear", as in NetHack.
- A type is learned when its effect is obvious, following the `unkn` / `nothing` logic in `potion.c: peffects` and `read.c: seffects`.
- Naming types (`#name`) waits for the extended-command prompt.

### Potions (`potion.c: peffects`, `healup`). `b` is +1 blessed, 0 uncursed, -1 cursed.

| Type | Effect | Known? |
|---|---|---|
| healing | heal `d(6+2b, 4)`; max HP +1 unless cursed if that overflows; cures food poisoning if blessed | yes |
| extra healing | heal `d(6+2b, 8)`; max HP +5 blessed, +2 uncursed; cures food poisoning unless cursed | yes |
| sleeping | asleep for `rn1(10, 25-12b)` turns | yes |
| confusion | confused for `rn1(7, 16-8b)` turns; 1 move in 5 goes a random way | yes |
| booze | confused `d(3,8)` turns unless blessed; +1 HP; +`10(2+b)` nutrition; cursed: pass out `rnd(15)` turns | no |
| fruit juice | +`10(2+b)` nutrition | no |
| sickness | blessed: lose 1 HP; otherwise lose `rn1(4,3)` of St, Dx or Con (not below 3) and `rnd(10)` HP | yes |
| water | +`rnd(10)` nutrition | yes |

### Scrolls (`read.c: seffects`, `chwepon`)

| Type | Effect | Known? |
|---|---|---|
| identify | identifies 1 item; if blessed, or 1 in 5 when uncursed, `rn2(5)` items, where 0 means all | yes |
| enchant weapon | wielded weapon +1, or blessed `rnd(3 - spe/3)`, or cursed -1; above +5 it evaporates 2 times in 3; a positive change removes a curse | if wielding |
| enchant armour | random worn piece, same amounts; above +3 it evaporates `rn2(spe)` times; blessed blesses it; a positive change removes a curse | if wearing |
| remove curse | uncursed: uncurses what you wield and wear; blessed: your whole pack; cursed: nothing | no |
| teleportation | moves you to a random free square on the level | yes |
| magic mapping | reveals the level's layout | yes |
| light | lights a radius-5 area (cursed: darkens it) | yes |

Confused scroll effects (NetHack changes most scrolls when read confused) are left for later. Reading while confused works normally for now.

## 6. Commands added

- `i` inventory, `g` pick up, `d` drop, `e` eat, `q` quaff, `r` read, `w` wield (`-` for bare hands).
- `W` wear and `T` take off.
- `:` look here and `\` discoveries.

Item prompts accept the item's letter. `?` lists the items that fit, `*` lists everything, and Esc cancels. Eating offers food on your square first.
