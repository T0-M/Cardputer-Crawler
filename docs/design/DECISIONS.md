# DECISIONS.md

Log of design decisions: date, decision, reason. Newest at the bottom.

| Date | Decision | Reason |
|---|---|---|
| 2026-11-30 | Scope of the first session is Milestone 0 only (design, no code) | admin's instruction |
| 2026-11-30 | **No pet or companion** | admin's choice. It keeps the game strictly one-hero and removes the `dog.c` work |
| 2026-11-30 | **Serious tone** | admin's choice |
| 2026-11-30 | **Session shape:** permadeath runs can be short, but a full game is very deep, as in NetHack | admin's choice |
| 2026-11-30 | No repository yet. Docs live in the project folder until one is created | admin's choice |
| 2026-11-30 | Minimap is **hidden by default and toggled with Tab** | admin: saves screen space for the 3D view |
| 2026-12-01 | **The 3D view is pixel graphics, not text characters**. The UI stays text | admin chose this on a decision card after seeing the mock-ups. Text characters at 40×15 couldn't reach the detail of the reference images |
| 2026-12-01 | **Hand-drawn style:** textured raycaster, dithered ramps for each material, ink outlines, parchment minimap | admin approved the `mockups/handdrawn/` set ("Looks good go ahead") |
| 2026-12-01 | Platform backend is **SDL2 and/or Linux framebuffer** instead of ncurses | Follows from the pixel view |
| 2026-12-01 | Enemy art is **open work** | admin: "we'll have to work on the enemies" |
| 2026-12-01 | **Monsters and items are NetHack-style letters in the 3D view for now**: dithered, inked, distance-scaled billboards. Sprites deferred | admin: "Enemies should be kept as ascii letters ie nethack style for now" |
| 2026-12-01 | ASCII fallback renderer **dropped** | admin chose "Pixel 3D view, text UI" over keeping a fallback |
| 2026-12-01 | **Keymap adopted:** movement on the arrow-printed cluster `; . , / l '`, NetHack letters kept, WASD as a preset. Assumes a Cardputer-style keyboard | admin: "Go ahead with recommended". Avoids displacing six core NetHack commands |
| 2026-12-01 | *(Proposed, not decided)* Adjacent creatures beside or behind you are always shown in the alerts | Makes up for losing NetHack's whole-room view in first person |
| 2026-12-01 | **Licence approach B: clean-room reimplementation.** The game's own licence is chosen later | admin chose this on a decision card. The raycaster leaves little NetHack code worth reusing, and B keeps every release option open |
| 2026-12-01 | **Premise and title left open** for now (options in `step2-licence-premise-titles.md`) | admin's choice |
| 2026-12-01 | Milestone 1 prototype: **turning takes no game time** (provisional, to revisit in the Milestone 2 turn-engine design) | Grimrock-style. Facing changes are free so the player can look around safely |
| 2026-12-01 | UI text uses the **X11 misc-fixed 5×8 font** (public domain), giving 64 columns at 320 px | No licence burden. Readable at 1.9" |
| 2026-12-01 | Device backend is the **raw Linux framebuffer** plus raw terminal input, with no dependencies. SDL2 is desktop-only for now | Fewest moving parts on the device. SDL2 under KMSDRM stays an option |
| 2026-12-01 | **No night-time / day-night cycle.** Outdoors is always day, and NPCs have no time-of-day schedules | admin: "Let's drop the night time option." It also removes the night palette and the night vision rules |
| 2026-12-01 | Milestone 2: **NetHack's movement-point loop**, including mcalcmove's random rounding to multiples of 12 | Fast and slow creatures feel different, and free turns can't be predicted (no melee kiting) |
| 2026-12-01 | **Flanking bonuses for both sides:** +2 to-hit from the side, +4 from behind, against the defender's facing | Brief's Grimrock-style positioning. Makes the alert strip matter |
| 2026-12-01 | **You can only attack the square you face.** Strafing or backing into a monster costs no time | Facing is a core pillar. Avoids accidental sideways attacks |
| 2026-12-01 | Monster table is our own (jackal, sewer rat, newt, gnome, cave bat), with values informed by NetHack | Clean-room approach B |
| 2026-12-01 | **Keymap revised after the hardware test:** move with the CardputerZero's printed arrows (Fn + F X Z C, Shift for strafe), NetHack keys for everything else (`,` pick up, `.` rest, `;` farlook, `<` `>` stairs) | admin: "we can use the cardputer directional keys for moving fN F, X, Z, C and keep nethack style for pickup etc". Replaces the `; . , / l '` cluster |
| 2026-12-01 | Milestone 3 items follow NetHack's rules (`docs/m3-items.md`). Potion appearances and scroll labels are our own words | Clean-room approach B |
| 2026-12-01 | A small hand-made second level ships with Milestone 3 so the stairs work before dungeon generation | admin couldn't use `<` / `>` on the device |
| 2026-12-02 | Item menus use a **plain dark background** (no parchment texture) | admin: "The inventory is hard to read, remove the textured background" |
| 2026-12-02 | **Enter also picks up** items | admin asked, to avoid pressing a modifier. No clash: --More-- and menus take Enter first |
| 2026-12-02 | Milestone 4: **NetHack-style room-and-corridor generation** on a 48×20 map, 10 levels, with a connectivity check NetHack doesn't have | Fits the full-map screen; rebuild guarantees the stairs are reachable |
| 2026-12-02 | Monsters that haven't seen you **wander**; once they do, they track you | Stops new arrivals from beelining across the level |
| 2026-12-02 | **Hit animations**: blood slash on a monster you hit, blood splotch over the view when hit; 4 frames of 55 ms each, drawn over one rendered frame | admin asked. Overlays keep it cheap on the CM0; a killed monster stays visible during its slash |
| 2026-12-02 | **Enter is a context key**: pick up if anything is on your square, otherwise open the closed door you face | admin asked. Items first because the door will still be there; a second Enter opens it. No prompt, so it stays one key |
| 2026-12-02 | **Enter also takes the stairs.** Order: pick up what's here, then stairs, then the door ahead | admin asked. Items stay first so nothing on the stairs gets left behind |
| 2026-12-02 | **Gravestone redrawn**: flat pale face (no dither) behind dark text, double-size RIP, fewer lines | admin: "The grave text is hard to read" |
| 2026-12-02 | **Four level looks** (sandstone, granite, mossy, brick), chosen from seed and depth; level 1 is always sandstone and neighbouring levels differ. Colours blended a quarter back to sandstone | admin asked for "some small variation in the visuals of the dungeons" |
| 2026-12-02 | Milestone 5 first slice: **start on the overworld** (dlvl 0) outside Fenwold; the dungeon begins at the old cistern; level 1's up stairs lead back out | admin: "when are we implementing the outside world?" |
| 2026-12-02 | Overworld stays **always daylight** | Follows the 2026-12-01 decision to drop night, even though the brief's Milestone 5 line still mentions day/night |
| 2026-12-02 | **Conversation is free** (no game time); walk into townsfolk or press Enter to talk; townsfolk can't be attacked | Ultima-style keyword talk without risk from wandering monsters mid-sentence |
| 2026-12-02 | **Brush costs two turns a step**; trees and the river block movement but not sight | "Travel costs time and food" from the design, kept simple |
| 2026-12-02 | Enter order becomes: pick up, stairs, talk, door | Talking slots in before doors; doors and people never share a square |
| 2026-12-02 | **Conversations are a choice of responses**, not typed keywords: number keys or Up/Down + Enter. New lines appear as NPCs mention things | admin: "conversations with npc's should be a choice of responses, rather than typing out". Replaces the typed-keyword design (mock-up H) |
| 2026-12-02 | **Scroll of return**: read in the dungeon to go to town; a gate stays where you read it, and the town gate takes you back and closes. Sold by Brother Aldous for 25 gold, rare loot (weight 8) | admin: players will come back to town, and retracing steps is tedious ("yes add the scroll") |
| 2026-12-02 | **Old Wenna identifies items for 15 gold** each | admin: "have one of the NPCs be able to identify items (at a cost)" |
| 2026-12-02 | **Quieter moor**: at most 3 wild animals, none within 6 squares of the walls or 3 of the road, no packs, arrivals 1 in 200 turns | admin: "there's too many creatures near town" |
| 2026-12-02 | **Three tree kinds** (broadleaf, pine, birch), grouped in stands by a fixed hash | admin: "have different varieties of trees, e.g. pine trees" |
| 2026-12-03 | **Saved games**: S (or the launcher closing the game) saves to `~/.cardputer-crawler.sav`, falling back to the passwd home or /var/tmp; the next start restores and removes it (single save, as DESIGN says). New games take a clock seed | admin: "using S to save quits the game … but when you start the game again, it doesn't load the last game" |
| 2026-12-03 | **Throwing** (`t`): one item flies the way you face, range Str/2 − weight/40 (max 10); daggers +2, spears 0, other weapons −2, non-weapons −2 and 1–2 damage; potions always break and splash the creature they hit (heal, drugged sleep, confusion, sickness halves HP), with vapours if they break next to you; townsfolk duck. Shown with a flight and splash animation | admin: "how do I throw a potion?" then "yes" to adding it |
| 2026-12-03 | **Strafe on Fn+B / Fn+N (Ins / End)**, also Fn+K / Fn+L (Home / PgUp), so it works with Fn locked; a lone Shift tap now applies to the next key (the keyboard's sticky Shift sent its release before the arrow, which is why Shift+Fn+Z/C failed) | admin: "the strafing buttons also dont work … possibly inst, end or page down?" |
| 2026-12-03 | **Esc opens a game menu** (new game with a y/n confirm, save and quit, help) when nothing else is open; Esc keeps cancelling prompts and closing overlays first | admin: "can we implement esc key to bring up a menu including new game, save and quit, and help?" |
| 2026-12-03 | **Larger 6x10 font** (X11 misc-fixed, public domain) for the message line, prompts and menus; menus go to 10 lines a page; a line too long for it falls back to 5x8 | admin: "make the text slightly larger at the very top of the screen … also in the inventory" |
| 2026-12-03 | **Stairs on the maps are arrows** (up for up stairs, down for down) filling the square, instead of the same step pattern for both | admin: "show the direction of the stairs on the mini map so you know which one is which" |
