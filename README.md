# Cardputer crawler: Milestone 2 (turn engine and combat)

A first-person, turn-based dungeon view for the M5Stack CardputerZero (320×170), drawn by a textured grid raycaster in the hand-drawn style approved in Milestone 0. Monsters and items are NetHack-style letters for now.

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

## Keys (default keymap from m0/step3-keymap.md)

| Key | Action | | Key | Action |
|---|---|---|---|---|
| `;` or ↑ | forward | | `o` / `c` | open / close the door ahead |
| `.` or ↓ | back | | `L` | look at the square ahead |
| `,` or ← | turn left | | `s` | wait a turn |
| `/` or → | turn right | | `Tab` | toggle minimap |
| `l` | strafe left | | `M` | full map (any key closes) |
| `'` | strafe right | | `S` | quit |
| `F` | fight ahead (even if empty) | | `h` | message history |

Stepping forward into a monster attacks it. You can only attack what you face: strafing or backing into a monster costs nothing and tells you to turn.

## Milestone 2: turn engine and combat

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
