# Installing on the CardputerZero (v0.6.7)

1. Copy the arm64 .deb to the device and install it (it replaces earlier versions):
   ```sh
   scp cardputer-crawler_0.6.7_arm64.deb pi@<device-ip>:/tmp/
   ssh pi@<device-ip> "sudo apt install /tmp/cardputer-crawler_0.6.7_arm64.deb"
   ```
2. A **Crawler** card with a stone-archway icon appears in the launcher within a few seconds. Select it and press Enter.
   If it doesn't show up, run `systemctl --user restart APPLaunch.service` on the device.
3. Keys: **Fn+F** forward, **Fn+X** back, **Fn+Z / Fn+C** turn, **Fn+B / Fn+N** (Ins / End) strafe left / right, which also works with Fn locked on (Shift+Fn+Z/C and `[` `]` still work too).
   NetHack keys for the rest: `,` pick up, Enter picks up, steps through a gate, takes the stairs, talks, or opens the door ahead, `d` drop, `i` inventory, `e` eat, `q` drink, `r` read, `t` throw, `w` wield, `W` wear, `T` take off,
   `<` `>` stairs, `:` look here, `;` look ahead, `.` rest, `s` search, `k` kick, `F` fight, `o` `c` doors, `\` discoveries, `h` log, `Tab` minimap, `M` map, `O` creatures as tiles or letters.
   `S` (Shift+s) saves and quits back to the launcher (Esc opens a menu with new game, save and quit, and help); starting Crawler again carries on where you left off. Holding Esc for about 3 seconds also closes it (that's the launcher's own exit).

## New in 0.6.7: larger text, clearer stairs on the maps
- The message line at the top, prompts, the inventory and every other menu use a larger 6x10 font (from 5x8). A message too long for the line in the larger font is shown in the small one, so nothing is cut off.
- Menus show 10 lines a page instead of 13; space turns the page.
- Stairs on the minimap and the full map are drawn as an arrow: pointing up for stairs up, down for stairs down.

## New in 0.6.6: the Esc menu
- Press **Esc** during play for a menu: **n** new game (it asks first, because the current game is lost), **s** save and quit, **h** help with all the keys. Esc again closes it.
- Esc still cancels prompts and closes maps and menus first, as before. Holding Esc for about 3 seconds is still the launcher's own exit.

## New in 0.6.5: strafing that works with Fn locked
- Strafe with **Fn+B** (Ins) for left and **Fn+N** (End) for right: the next two keys along from Fn+C. With Fn locked on (tap Fn twice), that's just B and N. Fn+K / Fn+L (Home / PgUp) do the same.
- Shift taps now count for the next key, as the keyboard intends, so Shift then Fn+Z/C strafes too.

## New in 0.6.4: throwing
- `t` throws one of anything you're not wearing, straight ahead the way you face. You see it fly.
- Daggers are made for throwing (+2 to hit) and spears throw well. Other weapons tumble (−2). Food, scrolls and the like do 1–2 damage. How far it goes depends on your strength and its weight (Str/2 less weight/40, up to 10 squares). It lands where it stops, so go and pick it up. Anything that falls in the river is lost.
- Potions always break. A flask that hits a creature splashes it: healing heals it fully, sleeping puts it to sleep for a while (nothing wakes it), confusion or booze makes it stagger about without fighting, sickness halves its health, and water or juice just soaks it. A clear effect identifies the potion.
- If a flask breaks next to you, you breathe the vapours: a little healing, drowsiness, or dizziness.
- Townsfolk duck out of the way.

## New in 0.6.3: saved games
- `S` now really saves. The next start restores the game (and removes the save, so each game is played once, as in NetHack). If the launcher asks the game to close (a normal stop signal), it saves first too.
- The save is `~/.cardputer-crawler.sav`. If the launcher starts the game with no usable home folder, it goes to the account's home from `/etc/passwd`, then `/var/tmp`.
- Each new game now has its own random seed (before, every new game was the same one). Dying ends the game for good; the next start is a new game.
- From a shell, `cardputer-crawler --new` starts a new game; quitting it replaces any older save.

## New in 0.6.1 and 0.6.2
- Fewer wild animals near town and the road; a round sun; pines and birches on the moor.

## New in 0.6.0: creature tiles
- Monsters and townsfolk are drawn as small pictures (16x16 tiles in the classic roguelike tile style) instead of letters. Every creature has its own tile, and each of the four townsfolk has their own look. Items are still letters.
- Press `O` (Shift+o) to switch creatures back to NetHack-style letters, and again to switch back. The game remembers your choice next time.

## New in 0.5.2
- Scroll of return: read it in the dungeon to go straight back to Fenwold. A gate opens where you read it, and the matching gate by the shrine takes you back down. Brother Aldous sells them for 25 gold, and they turn up rarely in the dungeon.
- Old Wenna identifies an item for 15 gold.

## New in 0.5.1
- Conversations are now a list of things to say. Press the number of a line, or move with Up/Down (Fn+F / Fn+X) and press Enter. Esc leaves.

## New in 0.5.0: the outside world
- You start on the road outside the walled town of Fenwold. The dungeon is down the worn steps in the ruin east of the river, and the stairs up from level 1 bring you back out.
- Walk into a villager (or press Enter facing them) to talk.
- The inn sells food, and the shrine heals you for a donation.
- Brush is slow going (two turns a step); trees and the river block your way. Wild animals roam outside the walls.
- It is always daytime.

## New in 0.4.3
- The gravestone is easier to read: a smooth pale face with dark lettering and a large RIP.
- Levels look a little different from each other. Level 1 is sandstone; deeper levels are granite, mossy stone or brick, with matching floors and ceilings. Neighbouring levels never share a look.

## New in 0.4.2
- Enter takes the stairs you're standing on, up or down. Enter does the first of these that applies: pick up what's on your square, take the stairs, open the door you face.

## New in 0.4.1
- Hit animations: a blood slash cuts across a monster when you hit it, and blood splashes over the view when you are hit. Each lasts about a fifth of a second.
- Enter opens the door you are facing. If something is lying on your square, Enter picks it up first; press Enter again to open the door.

## What's new in 0.4.0
- Every game is a new dungeon: random rooms and corridors over 10 levels, each kept as you left it.
- Doors can be locked or stuck; `k` kicks, `s` searches for hidden doors and passages, `.` rests.
- 23 kinds of monster, tougher as you go deeper, and new ones turn up over time.

## New in 0.3.2
- Enter picks up items too (same as `,`).

## New in 0.3.1
- Menus (inventory and item lists) now use a plain dark background instead of the parchment texture, so they are easier to read.

## New in 0.3.0
- Items: pick up, drop, inventory, wield, wear, eat, drink, read; hunger and corpses; potions and scrolls you identify by use.
- Movement on Fn+F/X/Z/C, NetHack keys for everything else.
- A small second level: `>` on the stairs in the north-east room.

## Earlier (0.2.1)
- 0.2.0 only read keys from a terminal, and always drew to /dev/fb0. On the CardputerZero the keyboard is an evdev device and the LCD can be a different framebuffer, so the picture froze.
- 0.2.1 reads the built-in keyboard directly. It picks the LCD the same way the launcher does, and it adds the launcher entry and icon.

## If something is still wrong
Run it over SSH with logging on, then press a few keys on the device keyboard (Fn+F, Fn+Z, `,` `<` `S`):
```sh
CRAWLER_DEBUG=1 cardputer-crawler 2> /tmp/crawler.log; cat /tmp/crawler.log
```
The log shows which framebuffer and keyboards it found and the code of every key. Please send it back.
Overrides: `CRAWLER_FB=/dev/fbN`, `CRAWLER_KBD=/dev/input/eventN`.

Frame-time check: `cardputer-crawler-headless --bench 50` (it gets about 65 ms per frame under emulation).

Remove with `sudo apt remove cardputer-crawler`.
