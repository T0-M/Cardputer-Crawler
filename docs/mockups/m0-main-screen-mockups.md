# Milestone 0, step 1: main play screen mock-ups

Every screen is exactly 40×15 (each one was checked by script). They come in two sets: Unicode, using only characters from the classic PC (CP437) console font so the device font is likely to have them, and a pure-ASCII fallback.

## Layout (minimap hidden, the default)

```text
row 1      message line (NetHack-style, --More-- when needed)
rows 2-12  col 1 = left alert gutter, cols 2-39 = 3D view (38×11), col 40 = right alert gutter
row 13     alert/compass strip: [N] facing at left, ▼x▼ in the centre when something is behind you
rows 14-15 status: HP Pw AC XL $ Turn / location, alignment, conditions
```
With **Tab** the minimap takes the right 12 columns and the 3D view shrinks to 26 columns (screen E).

**Alert rule used in these mock-ups:** a creature directly beside or behind you is always flagged, even outside the view cone. Its letter goes in the gutter (`◄ x ◄` / `► x ►`) or the strip (`▼x▼`). Arrows plus the letter mean colour is never the only cue.

## Depth rules shown

| Depth | Walls (Unicode / ASCII) | Monsters and items |
|---|---|---|
| 0 (your square, side walls) | `█` / `#` | (n/a) |
| 1 | `▓` / `%` | big block-letter glyph, about 7 rows |
| 2 | `▒` / `=` | single symbol |
| 3 | `░` / `:` | single symbol |
| beyond light radius | blank | not shown |

**I changed one thing from the brief:** it suggests `# % : .` for the ASCII walls, but a far wall made of `.` merged into the `.` floor dots right below it. So the ASCII shades are `# % = :`.

## A. Dungeon corridor (unlit), minimap hidden

Unlit corridor. Walls darken with distance (`█` beside you, `▓` one step out, `▒` two steps). A door sits two steps ahead, and a side passage opens on the right one step ahead (you can see its far wall). A rat is adjacent behind you, so the alert strip shows `▼r▼`.

**Unicode**

```text
You hear scrabbling behind you.         
 ████                              ████ 
 ██████▓▓                        ██████ 
 ██████▓▓▓▓▓                     ██████ 
 ██████▓▓▓▓▓▓▒▒▒┌──────┐▒▒▒▒▒▒▒▒▒██████ 
 ██████▓▓▓▓▓▓▒▒▒│      │▒▒▒▒▒▒▒▒▒██████ 
 ██████▓▓▓▓▓▓▒▒▒│    • │▒▒▒▒▒▒▒▒▒██████ 
 ██████▓▓▓▓▓▓▒▒▒│      │▒▒▒▒▒▒▒▒▒██████ 
 ██████▓▓▓▓▓▓▒▒▒│      │▒▒▒▒▒▒▒▒▒██████ 
 ██████▓▓▓▓▓.    .    .    .    .██████ 
 ██████▓▓  .   .   .   .   .   . ██████ 
 ████ .  .  .  .  .  .  .  .  .  . ████ 
─[N]────────────── ▼r▼ ─────────────────
HP:14(16) Pw:5(5) AC:6 XL:1 $:12  T:342 
Dlvl:1  Lawful  Hungry  Burdened        
```

**ASCII fallback**

```text
You hear scrabbling behind you.         
 ####                              #### 
 ######%%                        ###### 
 ######%%%%%                     ###### 
 ######%%%%%%===--------=========###### 
 ######%%%%%%===|      |=========###### 
 ######%%%%%%===|    o |=========###### 
 ######%%%%%%===|      |=========###### 
 ######%%%%%%===|      |=========###### 
 ######%%%%%.    .    .    .    .###### 
 ######%%  .   .   .   .   .   . ###### 
 #### .  .  .  .  .  .  .  .  .  . #### 
-[N]-------------- vrv -----------------
HP:14(16) Pw:5(5) AC:6 XL:1 $:12  T:342 
Dlvl:1  Lawful  Hungry  Burdened        
```

## B. Lit room, jackal at depth 1 (big glyph)

Lit room. The jackal one step ahead is drawn as a 7-row block letter `d`. Things farther away use their normal single symbol: a potion `!` two steps ahead and to the left, the down stairs `>` two steps ahead and to the right. A second jackal is beside you on your right, so the right edge of the view shows `► d ►`.

**Unicode**

```text
A jackal snarls. Another flanks you!    
                                        
                                        
                                        
                       ██               
 ░░░░░░░░░░░░░░░░░░░░░ ██ ░░░░░░░░░░░░░►
 ░░░░░░░░░░░░░░░░░░░░░ ██ ░░░░░░░░░░░░░d
 ░░░░░░░░░░░░░░░ ▄█▀▀▀▀██ ░░░░░░░░░░░░░►
 .      .!      ██     ██    .>     .   
  .    .    .   ██     ██  .    .    .  
   .   .   .   . ▀█▄▄▄▄██  .   .   .    
   .  .  .  .  .  .  .  .  .  .  .  .   
─[N]────────────────────────────────────
HP:11(16) Pw:5(5) AC:6 XL:1 $:12  T:351 
Dlvl:1  Lawful  Hungry  Burdened        
```

**ASCII fallback**

```text
A jackal snarls. Another flanks you!    
                                        
                                        
                                        
                       dd               
 ::::::::::::::::::::: dd :::::::::::::>
 ::::::::::::::::::::: dd :::::::::::::d
 ::::::::::::::: .ddddddd :::::::::::::>
 .      .!      dd     dd    .>     .   
  .    .    .   dd     dd  .    .    .  
   .   .   .   . 'ddddddd  .   .   .    
   .  .  .  .  .  .  .  .  .  .  .  .   
-[N]------------------------------------
HP:11(16) Pw:5(5) AC:6 XL:1 $:12  T:351 
Dlvl:1  Lawful  Hungry  Burdened        
```

## C. Outdoors by day

Day. The horizon sits on row 6, with a mountain silhouette and the sun's position (`☼`, mid-afternoon). A road runs ahead, a lake `~` lies to the right, distant trees are small `♣`, and a nearby tree is drawn large. Grass texture gets denser as it gets closer.

**Unicode**

```text
The road climbs north toward the hills. 
                                ☼       
                                        
   ♣♣♣       /\               /\        
  ♣♣♣♣♣     /  \      /\     /  \  /\   
 ♣♣♣♣♣♣♣___/    \____/  \___/    \/  \_ 
 ,♣♣♣♣♣   ♣ ♣   , /  \    ,  ~~~~~~~~   
   ,║  ,   ,    /      \   ,~~~~~~~~~~  
  , ║ ,   ,   /          \    ~~~~~~~~, 
 "  "  "  " /              \   "  "  "  
 "  "  "  /                  \ "  "  "  
 "  "   /                      \  "  "  
─[N]────────────────────────────────────
HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:1840 
Fenwold Moor  Day 3 15:40  Not Hungry   
```

**ASCII fallback**

```text
The road climbs north toward the hills. 
                                O       
                                        
   TTT       /\               /\        
  TTTTT     /  \      /\     /  \  /\   
 TTTTTTT___/    \____/  \___/    \/  \_ 
 ,TTTTT   T T   , /  \    ,  ~~~~~~~~   
   ,|  ,   ,    /      \   ,~~~~~~~~~~  
  , | ,   ,   /          \    ~~~~~~~~, 
 "  "  "  " /              \   "  "  "  
 "  "  "  /                  \ "  "  "  
 "  "   /                      \  "  "  
-[N]------------------------------------
HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:1840 
Fenwold Moor  Day 3 15:40  Not Hungry   
```

## D. Outdoors at night

Night, same spot as C. Stars and the moon `○` fill the sky and the hills show only as a silhouette. You can see about one step, so the lake and far trees vanish and only the near tree and the nearest ground stay visible. The colour mock would dim all of it to dark blue and grey.

**Unicode**

```text
Far off, something howls.               
    ·       *        ·       ○      ·   
  *     ·        ·       *        ·     
   ♣♣♣       /\    ·          /\   *    
  ♣♣♣♣♣     /  \      /\     /  \  /\   
 ♣♣♣♣♣♣♣___/    \____/  \___/    \/  \_ 
  ♣♣♣♣♣                                 
    ║                                   
    ║                                   
 "  "  "  " /              \   "  "  "  
 "  "  "  /                  \ "  "  "  
 "  "   /                      \  "  "  
─[N]────────────────────────────────────
HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:2290 
Fenwold Moor  Day 3 23:10  Hungry       
```

**ASCII fallback**

```text
Far off, something howls.               
    .       *        .       (      .   
  *     .        .       *        .     
   TTT       /\    .          /\   *    
  TTTTT     /  \      /\     /  \  /\   
 TTTTTTT___/    \____/  \___/    \/  \_ 
  TTTTT                                 
    |                                   
    |                                   
 "  "  "  " /              \   "  "  "  
 "  "  "  /                  \ "  "  "  
 "  "   /                      \  "  "  
-[N]------------------------------------
HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:2290 
Fenwold Moor  Day 3 23:10  Hungry       
```

## E. Same corridor as A, minimap toggled on (Tab)

Same moment as A with the minimap on. The 3D view shrinks from 38 to 26 columns and a 12-column map appears on the right. Your facing arrow `▲` sits in the middle, with the side passage, the door, the room beyond (with `>`) and the rat behind you.

**Unicode**

```text
You hear scrabbling behind you.         
 ███                    ███      N      
 ████▓                 ████  │·······│  
 ████▓▓▓▓              ████  │···>···│  
 ████▓▓▓▓▒▒┌────┐▒▒▒▒▒▒████  └───+───┘  
 ████▓▓▓▓▒▒│    │▒▒▒▒▒▒████      #      
 ████▓▓▓▓▒▒│   •│▒▒▒▒▒▒████      ###### 
 ████▓▓▓▓▒▒│    │▒▒▒▒▒▒████      ▲      
 ████▓▓▓▓▒▒│    │▒▒▒▒▒▒████      r      
 ████▓▓▓▓   .    .    .████      #      
 ████▓ .   .   .   .   ████      #      
 ███  .  .  .  .  .  .  ███             
─[N]────────────── ▼r▼ ─────────────────
HP:14(16) Pw:5(5) AC:6 XL:1 $:12  T:342 
Dlvl:1  Lawful  Hungry  Burdened        
```

**ASCII fallback**

```text
You hear scrabbling behind you.         
 ###                    ###      N      
 ####%                 ####  |.......|  
 ####%%%%              ####  |...>...|  
 ####%%%%==------======####  ----+----  
 ####%%%%==|    |======####      #      
 ####%%%%==|   o|======####      ###### 
 ####%%%%==|    |======####      ^      
 ####%%%%==|    |======####      r      
 ####%%%%   .    .    .####      #      
 ####% .   .   .   .   ####      #      
 ###  .  .  .  .  .  .  ###             
-[N]-------------- vrv -----------------
HP:14(16) Pw:5(5) AC:6 XL:1 $:12  T:342 
Dlvl:1  Lawful  Hungry  Burdened        
```

## Colour plan (16 colours, still readable in monochrome)

- Walls are grey: bright white beside you, light grey one step out, dark grey beyond. Doors are brown/yellow.
- Monsters and items use their usual NetHack-style colours (jackal yellow-brown, potion by its random appearance).
- Outdoors: sky blank, sun yellow, mountains grey, trees green, water blue, grass green, road brown. At night everything drops to dark blue and dark grey, with the moon and stars in white.
- Alert arrows in red, with the letter beside them, so the meaning never depends on colour.
- Status line: HP turns yellow then red as it drops, and conditions like Hungry are highlighted.

## Questions for you

1. **Wall style.** Do you like solid shaded walls? The other option is line-art walls (outlines drawn with `/ \ | _`, mostly hollow), which look lighter but carry less sense of depth on a small screen.
2. **Big glyph.** Is a block letter at depth 1 right, or would you prefer small hand-drawn ASCII art for each monster? Art is more evocative but means drawing hundreds of pieces.
3. **Gutters and strip.** Is it worth giving up two columns of the 3D view for the left/right alert gutters, or should all alerts go in the bottom strip?

---

## Decision, 2026-12-01: pixel 3D view, text UI

admin chose the pixel style (see `mockups/pixel/`) over these character screens.

- Pillar 3 changes from "ASCII, but 3D" to a **pixel first-person view at 320×170**. The message line, status lines, alerts, menus and overlays stay as compact bitmap-font text.
- The platform backend becomes **SDL2 or the Linux framebuffer** in place of ncurses. No ASCII renderer is kept.
- Monsters and items are drawn as **sprites at every depth**. NetHack letters remain on the minimap and the full map.
- The character mock-ups above are kept for reference only.

## Decision, 2026-12-01: hand-drawn style approved

admin approved the hand-drawn look in `mockups/handdrawn/`: a textured raycaster with dithered colour ramps for each material, ink outlines, and a parchment minimap. This replaces the flat pixel look in `mockups/pixel/`.

Open item: **enemy art needs more work.** The jackal sprite is a placeholder, and the monster art direction and pipeline still have to be settled.
