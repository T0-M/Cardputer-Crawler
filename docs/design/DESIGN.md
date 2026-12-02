# DESIGN.md: working title TBD

> Living design document. First draft, 2026-12-01 (Milestone 0).
> Items marked **[PENDING]** wait on a decision from admin. Items marked **[OPEN]** are known open work.

## 1. What this game is

A single-character, turn-based, first-person, grid-based dungeon crawler for the **M5Stack CardputerZero** (also builds on desktop Linux and macOS). Its systems are deep and NetHack-like: identification, hunger, prayer, luck, alignment, intrinsics, and "the DevTeam thinks of everything" responses. Its exploration and puzzles draw on Grimrock, Dungeon Master, Eye of the Beholder, Wizardry and Ultima. The tone is serious. Runs are permadeath and can be short, but a full game is long and deep.

## 2. Pillars (change only with admin's approval)

1. **One hero.** No party and **no pet** (decided 2026-11-30).
2. **Strictly turn-based.** Nothing happens until the player acts. NetHack-style speed and movement points, so fast and slow creatures still feel different.
3. **Hand-drawn pixel 3D, text UI.** *(Changed 2026-12-01 from "ASCII, but 3D".)* The first-person view is drawn in pixels at 320×170 by a textured grid raycaster in an etched, hand-drawn style: dithered colour ramps for each material, plus ink outlines. Messages, status, menus, dialogue and maps are compact bitmap-font text. A top-down map is always one key away.
4. **Deep, systemic, NetHack-like.**
5. **Hand-crafted wonder plus procedural replayability.** A designed overworld and special levels, plus procedurally generated dungeon levels.
6. **Readable on a 1.9" screen.** Clarity beats detail. Colour is never the only cue.

## 3. Premise, setting, title **[OPEN]**, left open on purpose for now (2026-12-01)

Options are in `m0/step2-licence-premise-titles.md`. The recommendation is **The Tithe**: every forty years the three gods of the Vale demand one sworn soul go alone into the ruins to recover the scattered shards of the Ember. The three gods are the Warden (law), the Wanderer (balance) and the Hollow (chaos). The suggested title is **Tithe**. Mock-ups already use Tithe placeholder names (Fenwold Moor, the Warden, Brother Aldous); all of them can be changed.

## 4. Screen and presentation

### 4.1 Main play screen (320×170, about 64×21 characters of 5×8 text)

```
y   0–9    message line (NetHack-style, --More--, history on h)
y  10–141  3D view, 320×132 (232×132 when the minimap is on)
y 142–149  alert/compass strip: facing letter at left, ▼x▼ centred when something is behind you
y 150–169  two status lines: HP Pw AC XL $ T / location, alignment, conditions
```

- **Minimap:** hidden by default and toggled with **Tab**. When on, it takes the right 88 px as an inked parchment sketch around the player, with a facing arrow.
- **Alerts:** a creature adjacent to your side or back is always flagged, even outside the view cone: a red arrow on that edge of the view plus the creature's letter (`► d`), or `▼r▼` in the strip for behind. There's always an arrow and a letter, never colour alone.
- Mock-ups: `mockups/handdrawn/A–E` (play screens) and `F–I` (inventory, full map, dialogue, death).

### 4.2 Renderer

- **Grid raycaster.** One ray per screen column, using DDA through the tile grid. Walls are one tile high. Floor and ceiling are cast per pixel. Facing is always one of 4 directions, but the renderer itself doesn't depend on that.
- **Procedural textures**, evaluated per pixel: irregular stone courses with bevels and cracks, flagstone floors, beamed ceilings, plank doors with iron bands. Outdoors: sky gradient and clouds, layered mountain silhouettes, grass, dirt road with ruts, water.
- **Lighting:** unlit areas fall off steeply from the hero's light source. Lit rooms are close to uniform. Outdoors is always daylight: **there is no night** (dropped 2026-12-01).
- **Style pass:** each pixel carries luminance, a material ID, depth and an object ID. Luminance is error-diffusion dithered into a 5-step ramp for that material (ink plus 4 tones). Ink lines are drawn wherever the object ID changes, on the nearer side.
- **Monsters and items: NetHack letters** *(decided 2026-12-01, for now)*. Each creature or object is a billboard showing its NetHack-style symbol (`d`, `!`, `)` and so on) in a bold font, coloured by its usual colour, dithered and inked like everything else, and scaled by distance. See `mockups/handdrawn/B2_room_letters_x3.png`. The billboard system stays, so art can replace letters later without renderer changes.
- **Budget:** 320×132 pixels, redrawn only after input. Allocation-free per frame, with textures possibly baked to small tables at load time if per-pixel noise proves too slow on the CM0. **[OPEN]** Measure this on the device in Milestone 1.
- **Palette:** a ramp set for each scene (dungeon, outdoor), at most 16 colours at once on screen, plus UI colours.

### 4.3 Enemy and item art

**For now, monsters and items are NetHack letters in the 3D view** (admin, 2026-12-01). Pictorial sprites (like the placeholder jackal in mock-up B) are deferred. If they come back, the open questions are art direction, facing views for flanking, animation, and how random item appearances are drawn.

## 5. Movement and controls

Full keymap: `m0/step3-keymap.md`.

*Keymap decided 2026-12-01; it assumes a Cardputer-style keyboard.*

- Movement uses the arrow-printed cluster: `;` forward, `.` back, `,`/`/` turn, `l`/`'` strafe. NetHack's letters stay as they are (`w` wield, `q` quaff, `e` eat and so on). A WASD preset can be switched on in the settings.
- `Tab` minimap, `M` full map, `G` travel, `X` auto-explore, `h` message history, `@` character sheet, `#` extended commands with Tab completion.
- Directed actions apply to the square you face. Direction prompts are always relative (forward, left, right, back).
- **[OPEN]** Whether turning costs game time (the proposal is free, as in Grimrock). Whether backing away from a monster gives it a free attack.
- Assumes the CardputerZero keyboard matches the original Cardputer layout. If it doesn't, only the movement cluster moves.

## 6. World structure

- **Overworld:** hand-designed, explored in the same first-person view, always in daylight (no day/night cycle), with travel time and food. The clock still runs for hunger and timeouts, but there are no time-of-day schedules: shops and temples are always open. It holds towns, villages, wilderness, ruins, shrines and dungeon entrances.
- **Towns:** shops (shopkeeper rules), temples with priests, an inn (rest, and the save point if used), quest givers.
- **Dialogue:** a numbered choice of responses (number key, or Up/Down and Enter). New lines appear when an NPC mentions something, highlighted in gold. *(Changed 2026-12-02 from typed Ultima-style keywords.)*
- **Dungeons:** several, each with its own theme, entered from the overworld. Most levels are procedural (rooms and corridors, caves, mazes), with hand-built special levels including Grimrock-style puzzle floors.
- **Main quest and endgame:** tied to the premise, which is still open.

## 7. Systems to adapt from NetHack

Each system gets a design note in its own milestone covering (a) how NetHack implements it, citing file and function and the formula; (b) our adaptation for 4-direction first-person play; and (c) the data tables we need. The order follows the brief's table (turn loop, movement, melee, monsters, AI, objects, identification, hunger, prayer/luck/alignment, attributes, experience, skills, spells, traps, shops, vision, level generation, engraving, artifacts, status effects, save/bones). Pets are dropped because there is no pet.

Adaptations already known:
- **No diagonals.** Doorway rules disappear. For squeezing past boulders and diagonal attacks, design notes are due in Milestones 2 and 4.
- **Facing:** attacks, searching, opening and talking all target the square ahead. Back and side attacks get bonuses for both sides (Grimrock-style).
- **Vision:** NetHack's vision and light become the raycaster's light radius plus a "seen" flag on each tile for the map.
- **Spells:** learned from books (NetHack), cast either from a menu (`Z`) or by typing their runes (`C`, Dungeon Master).

## 8. Technical architecture

- **C11.** Make targets: `desktop` and `device`. Dependencies kept minimal.
- `core/`: game state, rules, turn loop. No I/O.
- `render/`: raycaster, sprites, style pass, and the text UI, all drawn into a **pixel framebuffer** (palette-indexed 8-bit, 320×170 base).
- `platform/`: **SDL2** backend (desktop, and the device if SDL works under KMS/fbdev there) and a raw **Linux framebuffer** backend for the device. Each presents the framebuffer and reads keys. *(ncurses was dropped on 2026-12-01.)*
- Integer scaling for larger desktop windows. If the LCD isn't 320×170, the layout scales to the real resolution.
- Data-driven monsters, objects, spells, dialogue and special levels, in plain-text data files.
- Seeded deterministic RNG with NetHack `rn2`/`rnd`/`d()` semantics. Bugs replay from the seed plus an input log.
- NetHack-style single save, deleted on restore, with an explore mode for testing. Bones files are optional (later milestone).
- Tests: unit tests for formulas, and golden-image snapshot tests of the renderer at known map positions. This is the pixel equivalent of the brief's golden-file text snapshots.

## 9. Licence: clean-room (decided 2026-12-01)

**Option B: clean-room reimplementation.** We study NetHack's mechanics and write each one up in our own words (citing file and function), then write original code and original data tables. **No NetHack source, tables or distinctive text** (rumours, Oracle quotes, unique names, death messages) go into the game. Generic names like "jackal" are fine. The game's own licence (for example MIT, GPL-3.0 or commercial) is chosen when the repo is created or at release. Never copy names, text or art from Grimrock, Ultima or other commercial games.

## 10. Milestones

0. Design foundations (this document). Done. Premise and title are left open.
1. Renderer prototype: hard-coded test map, raycaster with the style pass, minimap, movement (turning and strafing), SDL2 desktop build plus device build, and a performance check on the CM0.
2. Turn engine and combat.
3. Items.
4. Dungeon generation.
5. Overworld. First slice done in 0.5.0 (`docs/m5-overworld.md`).
6. Deeper systems (spells, prayer, shops). Pets are dropped.
7. Puzzles and special levels.
8. Content, balance and endgame.
