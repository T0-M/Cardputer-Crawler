# Milestone 0, step 3: keymap

> **Superseded on 2026-12-01 for movement:** after testing on the device, movement moved to the CardputerZero's printed arrows (Fn + F X Z C; strafe on Fn+B / Fn+N since 0.6.5), and `,` `.` `;` `/` went back to their NetHack meanings. See DECISIONS.md and the README key table. The rest of this note still applies.

Adopted 2026-12-01 (admin approved the recommended scheme).

**Assumption:** the CardputerZero keyboard has the same layout as the original Cardputer:

```
 `  1  2  3  4  5  6  7  8  9  0  -  =  del
tab q  w  e  r  t  y  u  i  o  p  [  ]  \
fn shift a  s  d  f  g  h  j  k  l  ;  '  enter
ctrl opt alt z  x  c  v  b  n  m  ,  .  /  space
```
The arrow labels sit on `;` (up), `.` (down), `,` (left) and `/` (right). If the Zero differs, only the movement cluster below needs to move.

---

## The core idea: movement on the arrow cluster, NetHack letters stay

WASD movement would take six of NetHack's most-used letters (`w` wield, `a` apply, `s` search, `d` drop, `q` quaff, `e` eat), forcing players to relearn half the game. Instead, **movement uses the six keys around the printed arrows**, without Fn:

```
      l   ;   '          strafe-L   FORWARD   strafe-R
      ,   .   /          turn-L     BACK      turn-R
```

It's the same shape as Grimrock's QWE/ASD, mirrored to the right hand, and on a Cardputer held in both hands it falls under the right thumb. The only NetHack keys it displaces are `l` (vi-key movement, which we don't use), `;` (farlook), `,` (pick up), `.` (rest) and `/` (what-is), and each gets an easy new home (see below).

**WASD preset:** a settings option swaps movement to `w a s d` (forward, turn-L, back, turn-R) plus `q e` (strafe). The displaced NetHack commands then move to the uppercase or `#` keys listed in the last column of the table. Both presets live in a plain-text keymap file, so any key can be remapped.

## Movement and view

| Key | Action | Notes |
|---|---|---|
| `;` | Step forward | Moving into a monster attacks it (as in NetHack) |
| `.` | Step back | Monsters get a free swing if you back away while engaged (to be decided in the combat design) |
| `,` / `/` | Turn left / right 90° | Takes no game time (Grimrock-style); to be confirmed in the turn-engine design |
| `l` / `'` | Strafe left / right | |
| `Tab` | Toggle minimap | Off by default, per your request |
| `M` | Full-screen map | Scrollable, with annotations (see screens) |
| `G` | Travel | Pick a remembered spot or `<` / `>` on the map; walks there, stopping when anything appears |
| `X` | Auto-explore | DCSS-style; stops on monsters, items and messages |
| `<` / `>` | Go up / down stairs or ladder | Shift+`,` / Shift+`.` on the Cardputer |
| `s` | Search / wait one turn | NetHack's `s` already passes the turn; a count like `20s` rests |
| `0`–`9` | Count prefix | `20s`, `3;`, etc. |

## Interacting with the square ahead

All directed actions apply to **the square you face**, so no direction prompt is needed. A direction prompt appears only when it matters (zapping; throwing turned out simpler without one and always goes the way you face), and it uses the movement keys as forward/left/right/back, always relative to your facing.

| Key | Action |
|---|---|
| `o` / `c` | Open / close the door ahead |
| `k` | Kick ahead (NetHack's `^D`, moved here to avoid a Ctrl chord) |
| `F` | Fight ahead without moving (hit even if nothing is visible) |
| `:` | Look here (what's on your square) |
| `L` | Look ahead: inspect the square and the creature you face (replaces farlook `;`) |
| `g` | Pick up (replaces `,`) |
| `u` | Use a lever, button, keyhole, niche or fountain ahead (context action; `#` commands still exist) |

## Items (NetHack letters kept)

| Key | Action | | Key | Action |
|---|---|---|---|---|
| `i` | Inventory | | `w` | Wield |
| `a` | Apply | | `x` | Swap primary/secondary weapon |
| `d` | Drop | | `D` | Drop several |
| `e` | Eat | | `q` | Quaff |
| `r` | Read | | `z` | Zap a wand |
| `t` | Throw | | `f` | Fire from quiver |
| `Q` | Set quiver | | `W` / `T` | Wear / take off armour |
| `P` / `R` | Put on / remove accessory | | `E` | Engrave |
| `$` | Count gold | | `[` / `=` / `"` / `(` | List armour, rings, amulets, tools |

## Magic, gods, talk

| Key | Action |
|---|---|
| `Z` | Cast a known spell from a menu |
| `C` | Rune casting: type the rune sequence directly (Dungeon Master-style); learned spells show their runes in the `+` list |
| `+` | List known spells and runes |
| `#pray` / `#offer` | Pray / sacrifice (also on `#` menu) |
| `y` | Talk to the creature ahead. Opens keyword dialogue; type a topic, Enter to ask, `bye` or Esc to leave |
| `p` | Pay a shopkeeper |

## Information and system

| Key | Action |
|---|---|
| `?` | Help (key list, which also replaces NetHack's `/` what-is) |
| `^P`-style history: `h` | Message history (Ctrl chords avoided; `h` is free since there are no vi-keys) |
| `^X`-style status: `@` | Character sheet: attributes, intrinsics you know about, alignment, god |
| `#` | Extended command prompt, with **Tab completion** |
| `n` | Annotate the current map square (Wizardry-style notes on the auto-map) |
| `S` | Save and quit |
| `Esc` | Cancel / close overlay (mapped to `` ` `` on the Cardputer if there's no Esc key) |
| `Enter` | Confirm / dismiss `--More--` |
| `space` | Dismiss `--More--`, page down in menus |

## Menus

Every menu works the NetHack way: item letters select, `space` or `>` pages forward, `<` back, `Enter` confirms, `Esc` cancels. With 64-ish columns of text at 320 px, one page holds about 14 inventory lines.

## Clash check

- No letter is assigned twice in the default preset. `L` replaces farlook, `g` pick up, `s` rest, `?` what-is, `k` kick, `h` history and `@` status.
- No Fn or Ctrl chords are needed for play. Shift is only used for uppercase letters and `< > : ? # @ $`, which a NetHack player expects.
- Displaced in the WASD preset: wield → `x` (swap moves to `X`), apply → `u`, search → `S` (save moves to `#save`), drop → `D` only, quaff → `#quaff` / `Q`-menu, eat → `#eat` / `E`-menu. That's why it isn't the default.
