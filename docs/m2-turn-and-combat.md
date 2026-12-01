# Milestone 2 design note: turn engine and combat

Clean-room note (licence approach B). This describes how NetHack 3.6.7 does each thing, in our own words, citing file and function. Then it says what we do. No NetHack code or text is copied into the game. Monster numbers are our own table, *informed by* NetHack's values.

## Goal and acceptance criteria

Goal: the test level becomes a fight. Creatures of different speeds wake, close in on you along the 4-way grid, flank you, and trade blows using NetHack-faithful formulas. You can die, see a tombstone, and start again.

- [x] Seeded deterministic RNG with `rn2` / `rnd` / `d(n,x)` semantics. `--seed N` plus `--keys` reproduces a game exactly.
- [x] Movement-point turn loop. A speed 6 creature acts about every other turn, speed 12 once a turn, speed 22 about 1.8 times a turn, with NetHack's random rounding.
- [x] At least 5 monster kinds with different speeds and attacks, each waking, chasing, attacking and sometimes fleeing.
- [x] Melee both ways with to-hit, damage, AC, HP. Side and back attacks get bonuses for both sides.
- [x] HP regeneration, experience and level gain, corpses left behind.
- [x] Message log (`h`) and `--More--` when a turn produces more text than fits.
- [x] Death screen with tombstone and summary, then restart.
- [x] Unit tests for the formulas and the speed system. Golden screenshots refreshed.

## 1. Time and speed

**NetHack** (`allmain.c: moveloop`, `mon.c: mcalcmove`): a normal action costs `NORMAL_SPEED` (12) movement points. When the hero acts, 12 points are spent. Then monsters with at least 12 points act (`movemon`), spending 12 each time, until neither side can act. At that point a new turn starts. Each monster gains `mcalcmove()` points, the hero gains their speed (12, plus a free 12 on 1/3 of turns when intrinsically Fast or 2/3 when Very fast), reduced by encumbrance, and the turn counter `moves` goes up. `mcalcmove` takes the species speed, applies slow (×2/3) or fast (×4/3), then **rounds randomly to a multiple of 12**. The remainder `r = speed % 12` becomes an extra 12 with probability `r/12`. So speed 6 gives 0 or 12, averaging one action every two turns, and the player can't predict free turns.

**Ours:** the same loop and the same random rounding. Turning in place stays **free**, a Milestone 1 decision noted in DECISIONS.md. Encumbrance arrives with items in Milestone 3.

## 2. Hitting a monster

**NetHack** (`uhitm.c: find_roll_to_hit`): `tmp = 1 + Luck + abon() + monster AC + u.uhitinc + hero level`, plus +2 if the target is stunned, +2 if fleeing, +2 if asleep (which wakes it), +4 if it can't move, minus encumbrance and trap penalties, plus the weapon's to-hit (`hitval`: enchantment plus object bonus) and skill bonus (`weapon.c: weapon_hit_bonus`). The attack **hits if `tmp > rnd(20)`**. `abon()` (`weapon.c`) is a Strength term (−2 to +3) plus a Dexterity term, plus **+1 while the hero is below level 3** (a deliberate early-game kludge).

**Damage** (`uhitm.c: hmon_hitmon`, `weapon.c: dmgval`, `dbon`): the weapon's small or large damage die plus enchantment, plus `dbon()` for Strength (St 16–17 gives +1, 18 gives +2, and so on), plus the skill damage bonus.

**Ours:** the same formula. Luck, uhitinc and skills are fixed at 0 until their milestones. Two additions for first person:
- **Flanking:** striking a creature from its side gives +2 to-hit, and from behind +4. Every creature has a facing (the last direction it moved or attacked).
- **Facing:** you can only attack the square **in front of you**, by stepping into it (`;`) or with `F`. Strafing or backing into a monster costs no time and tells you to turn.

## 3. Being hit

**NetHack** (`mhitu.c: mattacku`): `tmp = AC_VALUE(your AC) + 10 + monster level`, with +4 if you can't move, −2 if it can't see you, −2 if it's trapped, and a minimum of 1. Attack number *i* hits **if `tmp > rnd(20 + i)`**, so later attacks in a sequence hit less often. `AC_VALUE` is AC itself when AC ≥ 0, otherwise a random `−rnd(−AC)`. Damage is the attack's `d(n, x)`, and if your AC is negative it's reduced by `rnd(−AC)` (minimum 1) (`mhitu.c: hitmu`).

**Ours:** the same, plus the flanking bonus (+2 side, +4 behind, measured against your facing). Being hit from behind is the danger that the alert strip warns about.

## 4. Monster hit points

**NetHack** (`makemon.c: newmonhp`): level 0 monsters get `rnd(4)` HP. Others get `d(level, 8)`. **Ours:** the same.

## 5. Experience and levels

**NetHack** (`exper.c: experience`, `newuexp`): XP for a kill is `1 + level²`, plus extra for AC below 3, speed above 12 (+3, or +5 above 18), and special attack or damage types. Reaching level *L+1* needs `10 × 2^L` XP for L < 10 (20, 40, 80, …).

**Ours:** the same thresholds. XP is `1 + level²`, +3 or +5 for speed, and +5 for a weapon attack. On levelling up, max HP goes up by `rnd(8)` (a placeholder until role tables exist).

## 6. Hit point regeneration

**NetHack** (`allmain.c: regen_hp`): at level 9 or below, you heal 1 HP when `moves % ((30 + 12) / (level + 2) + 1) == 0`, which is every 15 turns at level 1. Above level 9 it's every 3 turns, and the amount depends on Constitution. **Ours:** the same at level 9 and below. Above that, 1 HP every 3 turns until Constitution exists.

## 7. Monster behaviour (simplified, our own)

NetHack's `monmove.c: m_move / dochug` is large. Our first cut:
- **Waking:** each turn a sleeping monster wakes if you're within 8 squares with a clear line of sight, or adjacent. Attacking it wakes it, and NetHack's +2 to-hit against sleepers applies.
- **Chasing:** a breadth-first search over passable squares (4-way, no diagonals). The monster steps to the neighbour closest to you. Animals can't open doors. Humanoids (G) can.
- **Attacking:** when orthogonally adjacent, it turns to face you and attacks. Without diagonals, a monster at a corner has to step round first.
- **Fleeing:** at ≤ 1/3 HP there's a 1-in-3 chance per turn to flee for a few turns (you get NetHack's +2 to-hit against fleeing monsters).
- **Erratic flyers** (bats) move randomly on 1/3 of their actions.

## 8. Monster table (ours, for the test level)

| Sym | Name | Lvl | Speed | AC | Attack | Notes |
|---|---|---|---|---|---|---|
| `d` | jackal | 0 | 12 | 7 | bite 1d2 | packs |
| `r` | sewer rat | 0 | 12 | 7 | bite 1d3 | |
| `:` | newt | 0 | 6 | 8 | bite 1d3 | slow |
| `G` | gnome | 1 | 6 | 10 | weapon 1d6 | opens doors |
| `B` | cave bat | 0 | 22 | 8 | bite 1d4 | erratic, fast |

Hero (fixed until roles exist): St 16, Dx 14, level 1, 16 HP, AC 6, wielding a +1 long sword (d8, +1 to-hit, +1 damage).

## 9. Messages

Every message from a turn is queued. The top line shows as many as fit. If more remain, it ends with `--More--` and the next key shows the rest without taking an action. `h` shows the last 15 messages.

## 10. Death

At 0 HP: a tombstone with your name, how you died, the turn and the depth. Any key starts a new game; `S` quits. NetHack's "Do you want your possessions identified?" waits for items in Milestone 3.
