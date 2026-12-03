# Cardputer crawler: Milestone 4 (dungeon generation)

A first-person, turn-based dungeon view for the M5Stack CardputerZero (320×170), drawn by a textured grid raycaster in the hand-drawn style approved in Milestone 0. Monsters and townsfolk are 16x16 tiles (or NetHack-style letters, press `O`); items are letters.

Working title is still open. Licence approach: clean-room (no NetHack code or text); the project licence is not chosen yet.

## Build and run

```sh
# desktop (Linux/macOS), needs SDL2 dev files (Debian/Ubuntu: apt install libsdl2-dev, macOS: brew install sdl2)
make desktop
./bin/crawler            # --scale N window size (default 3), --seed N for a reproducible game

# device: build on the CardputerZero itself (needs gcc + make, no other libraries)
make device
./bin/crawler-fb         # draws on the LCD, reads the built-in keyboard (evdev) and the terminal
#   CRAWLER_DEBUG=1 ./bin/crawler-fb        logs the framebuffer, keyboards and key codes to stderr
#   CRAWLER_FB=/dev/fbN, CRAWLER_KBD=/dev/input/eventN   override what it picks
#   or cross-compile: make device CC=aarch64-linux-gnu-gcc
#   make deb builds static arm64/armhf packages with a launcher entry (icon + .desktop)

# tests (headless, no SDL needed)
make test                # core unit tests + golden screenshot comparison
make golden              # re-record goldens after an intended visual change

# performance check (run this on the device)
./bin/crawler-headless --bench 100     # make headless first
```

## Keys

Movement uses the CardputerZero's printed arrows (**Fn + F X Z C**, or the arrow keys on a desktop). Everything else follows NetHack.

| Key | Action | | Key | Action |
|---|---|---|---|---|
| Fn+F / ↑ | forward | | `,` `g` | pick up |
| Fn+X / ↓ | back | | `d` | drop |
| Fn+Z / ← | turn left | | `i` | inventory |
| Fn+C / → | turn right | | `e` `q` `r` | eat, drink (quaff), read |
| Fn+B / Fn+N (Ins / End), Shift+Fn+Z/C, `[` `]` | strafe left / right | | `w` `W` `T` | wield, wear, take off |
| `<` `>` | climb / descend stairs | | `:` | look here |
| `F` | fight ahead (even if empty) | | `;` or `L` | look at the square ahead |
| `.` or `s` | rest / search one turn | | `\` | discoveries |
| `o` / `c` | open / close the door ahead | | `h` | message history |
| `Tab` | toggle minimap | | `M` | full map |
| `S` | save and quit (the next start carries on) | | Esc | cancel a prompt or menu; otherwise the game menu (new game, save and quit, help) |
| `O` | creatures as tiles / letters (remembered) | | `t` | throw (the way you face) |
| Enter | pick up if anything is here, else step through a gate or take the stairs, else talk to who you face, else open the door ahead | | | |

Item prompts take the item's letter. `?` lists the items that fit and `*` lists everything. Stepping forward into a monster attacks it. You can only attack what you face: strafing or backing into a monster costs nothing and tells you to turn.

Hits are animated: a blood slash on a monster you hit (a monster you kill stays in view until the slash finishes), and a blood splotch over the view when you are hit. See `src/render/fx.c`.

Each level has one of four looks (sandstone, granite, mossy stone, brick): a palette swap for stone, floor and ceiling plus small changes to brick size, floor slabs, beams and moss. Level 1 is always sandstone. See `palette_theme()` and `view3d_theme()`.

## Creature tiles (0.6.0)

Creatures are drawn as 16x16 tiles in the style of classic roguelike tilesets: flat colours, a black outline, side view. They're our own art, not NetHack's tiles, which come under the NetHack General Public License (the project is clean-room). The tiles stand one square tall on the floor, keep their pixels crisp, dim in three steps with distance and darkness, and are mirrored to face the way the creature faces.

- The art is plain text in `assets/tiles/creatures.txt`: a 28-colour palette, 18 templates and one line per species (template plus colour swaps, so the jackal, coyote, dingo, fox and wolf share a body). `python3 tools/mktiles.py [preview.png]` regenerates `src/render/tiles.h`. There's one tile per species, in `SPECIES` order, then one per townsperson. A compile-time check catches a missing tile.
- `O` switches between tiles and letters. The choice is kept in `~/.cardputer-crawler` (`creatures=tiles` or `creatures=ascii`). `--ascii` / `--tiles` override it for one run, and `--shot` and `--bench` ignore the file so tests stay reproducible.

![All creature tiles](docs/screenshots/m6_tiles.png)
![Hobb at the gate](docs/screenshots/m6_gate.png) ![A jackal](docs/screenshots/m6_fight.png)

## Milestone 5: the overworld

The game starts on the road outside the walled town of Fenwold. Walk into a villager (or press Enter facing them) to talk, then pick what to say with a number key (or Up/Down and Enter). Esc leaves. The inn sells food, the shrine heals for a donation and sells scrolls of return (a gate home and back), Old Wenna identifies items for a fee, and the dungeon starts at the old cistern east of the river. It is always daytime. Design note: `docs/m5-overworld.md`.

![Road to Fenwold](docs/screenshots/m5_town_road.png) ![Talking to Marta](docs/screenshots/m5_talk.png)

## Milestone 4: dungeon generation

The design note is `docs/m4-dungeon.md`: how NetHack 3.6.7 builds a level, in our own words, plus our changes.

- [x] Random room-and-corridor levels on a 48×20 map, built the NetHack way: rooms sorted left to right, joined in four passes, corridors dug door to door, extra corridors that can dead-end
- [x] Doors: empty doorways, open, closed, locked and hidden, with NetHack's odds. Doors can stick; `k` kicks them in; `s` searches for hidden doors and passages
- [x] Lit and dark rooms (darker deeper), dark corridors
- [x] 10 levels, each kept exactly as you left it; up and down stairs in different rooms, always connected
- [x] 23 monster kinds chosen by depth and your level, packs (jackals, ants, orcs, spiders), multi-attack monsters (rothe, soldier ant)
- [x] New monsters arrive over time (1 in 70 turns) out of sight and wander until they spot you
- [x] Objects and gold placed room by room
- [x] The fixed test levels stay behind `--testmap` for the tests; 102 unit tests, 17 golden screenshots

## Milestone 3: items (done)

The design note is `docs/m3-items.md`: NetHack 3.6.7's object, inventory, hunger and identification rules in our own words, with file and function, plus our changes.

- [x] Our own table of 33 object types: 7 weapons, 7 armour pieces, 4 foods (with corpses), 8 potions, 7 scrolls, gold. Random generation follows NetHack's curse and enchantment odds
- [x] Inventory a–z with stacking, class-grouped menus, weight and carrying capacity. Burdened to Overloaded slow you down as in NetHack
- [x] Pick up (menu when several things lie there), drop, wield (cursed weapons weld), wear and take off with delays (cursed armour sticks), AC from worn armour
- [x] Hunger: 900 to start, Hungry, Weak (−1 St), Fainting, starvation; multi-turn meals that can be interrupted (partly eaten food remembers what's left); choking if you overeat while Satiated
- [x] Corpses: chance to leave one, eating time from weight, rot, food poisoning (deadly unless cured), and they rot away after about 250 turns
- [x] Potions and scrolls get shuffled appearances each game (our own colour words and invented labels). Types become known when the effect is obvious. Scroll of identify; discoveries list (`\`)
- [x] A small second level so `<` and `>` work (real dungeon generation is Milestone 4)
- [x] Keyboard: Fn+F/X/Z/C move on the device, NetHack letters for everything else
- [x] 81 unit tests and 14 golden screenshots at the time

## Milestone 2: turn engine and combat (done)

The design note is `docs/m2-turn-and-combat.md`: NetHack 3.6.7's formulas described in our own words, with file and function, plus our adaptations.

- [x] Seeded RNG (`rn2`/`rnd`/`d` semantics); `--seed N --keys ...` reproduces a game exactly
- [x] NetHack's movement-point loop with random speed rounding: newts and gnomes (6) act every other turn on average, jackals (12) once, cave bats (22) about 1.8 times
- [x] Five monster kinds (jackal, sewer rat, newt, gnome, cave bat): wake on sight, chase along the 4-way grid (breadth-first), attack when adjacent, flee when badly hurt; gnomes open doors and bats fly erratically
- [x] Melee both ways using NetHack's to-hit and damage formulas, plus **flanking**: +2 from the side, +4 from behind, for both sides. Being bitten from behind says so
- [x] HP regeneration (every 15 turns at XL1), experience and level gain, corpses (`%`) left behind
- [x] Message queue with `--More--`, message history (`h`), HP shown gold below 2/3 and red below 1/3
- [x] Death: tombstone, cause, turn and level; any key starts a new game (next seed), `S` quits
- [x] 36 unit tests (formulas, speed averages, chasing, combat, death/restart, regen, paging, determinism) and 8 golden screenshots

## Milestone 1: renderer (done)

- Textured raycaster, hand-drawn style pass, letter billboards, minimap (Tab), full map (M), SDL2 and framebuffer backends
- Desktop timing is about 6.6 ms a frame. **Still not run on a real CardputerZero.**

## Layout

```
src/core/game.[ch]       game state, test level, movement, turn loop, monsters, melee (no I/O)
src/core/monst.[ch]      monster species table
src/core/rng.[ch]        seeded RNG
src/render/view3d.c      raycaster, textures, billboards, style pass
src/render/ui.c          text, alerts, minimap, full map, render_frame()
src/render/palette.[ch]  256-colour palette: UI colours + 5-step ramp per material
src/render/noise.[ch]    deterministic hash / value noise
src/render/font5x8.h     5x8 font from X11 misc-fixed (public domain)
src/platform/sdl.c       SDL2 backend
src/platform/fbdev.c     Linux framebuffer + evdev keyboard backend (finds the ST7789 LCD like the launcher)
assets/icon_*.png        launcher icon (tools/icon/make_icon.py draws it)
src/platform/null.c      headless backend for tests
src/keymap.c, main.c     key mapping, game loop, --keys/--shot/--bench
tests/                   unit tests, golden screenshots (tests/shots.txt lists them)
tools/mkdeb.sh           builds the static arm64/armhf .deb packages into dist/
tools/mockup-gen/        Python scripts that drew the hand-drawn mock-ups
docs/design/             project brief, DESIGN.md, DECISIONS.md, licence/premise and keymap notes
docs/mockups/            screen mock-ups (pixel and hand-drawn), with notes
docs/screenshots/        screenshots from the real build
```

Prebuilt .deb packages are attached to the GitHub releases, not kept in git.

## Known limits and next steps
- Golden screenshots are byte-exact and per-platform: floating-point results can differ on ARM, so re-record them there once after checking by eye.
- Letter billboards are scaled up from the 5×8 font, so they look chunky up close. A larger bitmap font just for billboards would look better.
- Monster AI is deliberately simple (no ranged attacks, no item use, no groups). Items, inventory and hunger come in Milestone 3.
- Backing away from an adjacent monster doesn't yet give it a free attack. Still open in DESIGN.md.
