# Milestone 4: dungeon generation

Clean-room design note. It describes how NetHack 3.6.7 builds an ordinary room-and-corridor level, in our own words with file and function names, then our adaptation. No NetHack code or tables are copied. The monster table is our own.

## 1. Rooms (`mklev.c: makerooms`, `rect.c`)

**NetHack.** NetHack keeps a list of free rectangles. It places random rooms inside them until it runs out of space or reaches the room limit. Each room has a one-square wall, and rooms never touch. The rooms are then sorted from left to right (`sort_rooms`), so joining neighbouring indices joins rooms that are near each other.

**Ours.**
- The map is 48×20 rather than 80×21: it still fits the full-map screen at 6×7 pixels per square.
- We use rejection sampling, not free rectangles: up to 300 attempts at rooms with interiors of 3–9 by 2–4 squares, at most 10 rooms.
- A candidate is accepted when its walls keep at least one square of solid rock from every other room.
- Rooms are sorted left to right, as in NetHack.

## 2. Corridors (`mklev.c: makecorridors`, `join`; `sp_lev.c: dig_corridor`)

**NetHack.** `makecorridors` joins rooms in four passes:
1. Each room to the next one. There is a 1-in-50 chance per join to stop this pass early.
2. Each room to the one after next, if they aren't already connected. A small union-find array, `smeq`, records which rooms are connected.
3. Any pair that is still unconnected.
4. `rn2(nroom) + 4` extra corridors between random rooms. These "nxcor" corridors may give up partway (1 in 35 per square), leaving dead ends.

`join` puts a door on the walls that face each other, using `finddpos` to pick a wall square with no door beside it (`okdoor`). It then digs from door to door. The digger heads for the target, now and then switching axis when the remaining distances allow it. If the way ahead is blocked it turns, and as a last resort it backs up. 1 corridor square in 100 is made secret.

**Ours.** The same four passes, the same door placement and the same digging rules, written from that description. Afterwards we check that the down stairs can be reached from the up stairs, counting hidden doors and passages as open. If they can't, the level is rebuilt (NetHack doesn't check this, and on very rare occasions leaves a level split in two).

## 3. Doors (`mklev.c: dodoor`, `dosdoor`)

**NetHack.**
- 1 door in 8 is secret.
- Of the visible ones, 2 in 3 are empty doorways.
- The rest have a door: open 1 time in 5, otherwise locked 1 in 6, otherwise closed.
- A secret door is locked 1 time in 5.

**Ours.** The same odds. Kicking (`k`, `dokick.c`) breaks a closed or locked door when `rnl(35)` is below the average of Strength, Dexterity and Constitution. A broken door leaves an empty doorway. Opening a closed door (`lock.c: doopen`) can stick: it works when `rnl(20)` is below the same average. Traps in doors come with traps, in a later milestone.

## 4. Hidden doors and passages (`detect.c: dosearch0`)

**NetHack.** Searching (`s`) checks the 8 squares around you. Each hidden door or passage is found when `rnl(7)` comes up 0, about 1 time in 7 with Luck 0. Lenses and searching artifacts improve the odds.

**Ours.** The same, without the bonuses. Luck is always 0 for now.

## 5. Light (`mklev.c: litstate_rnd`)

**NetHack.** A room is lit when `rnd(1 + depth) < 11` and `rn2(77)` is non-zero. Nearly every room is lit near the top. Below depth 10 rooms get darker. Corridors are always dark.

**Ours.** The same.

## 6. Stairs and filling the rooms (`mklev.c: makelevel`, `mkstairs`)

**NetHack.**
- The down stairs go in one random room and the up stairs in a different one.
- In each room, a monster appears 1 time in 3 (never in the room with the up stairs at level creation).
- An object appears 1 time in 3, then more while `!rn2(5)`.
- Gold appears 1 time in 3.
- Traps, fountains, sinks, altars, graves and boxes come in later milestones.

**Ours.** The same. Monsters placed at level creation are asleep 2 times in 3, and wake when they see you, as in Milestone 2.

## 7. Choosing monsters (`makemon.c: rndmonst`, `m_initgrp`)

**NetHack.**
- A random monster is drawn from species whose difficulty lies between `depth / 6` and `(depth + XL) / 2`, weighted by frequency (with alignment adjustments).
- Some species come in small groups (`rnd(3)`) or large ones (`rnd(10)`). The group is divided by 4 below XL 3 and by 2 below XL 5, but is always at least 1.

**Ours.**
- The same window, using each species' level as its difficulty.
- The table now has 23 species: newt, gecko, jackal, coyote, fox, dingo, wolf, sewer rat, giant rat, cave bat, kobold, large kobold, gnome, gnome lord, gnome king, hobbit, dwarf, hill orc, homunculus, giant ant, soldier ant, cave spider and rothe.
- All of them fight in melee. The rothe has three attacks and the soldier ant has two, each rolled separately, with the to-hit target growing by one per attack (`mhitu.c: mattacku`).
- Special abilities (sleep bites, poison, digging) come later.

## 8. New arrivals (`allmain.c: moveloop`)

**NetHack.** Each turn there is a 1-in-70 chance of a new random monster, placed out of your sight (1 in 50 below the Castle, 1 in 25 once you carry the Amulet).

**Ours.**
- 1 in 70, placed at least 10 squares away and out of your line of sight.
- New monsters start awake but haven't noticed you. Until they see you they wander. Once they see you they hunt you down (the `track` flag).

## 9. Levels kept

Each level is kept when you leave it: map, flags, what you have seen, monsters and objects. It is restored exactly when you return. The dungeon has 10 levels for now, and rubble blocks the stairs at the bottom.

## 10. Test levels

The fixed Milestone 1–3 levels remain behind `--testmap`, so the golden screenshots and unit tests stay stable while the generator changes. Shots whose name starts with `gen_` use generated levels.
