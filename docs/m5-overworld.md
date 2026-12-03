# Milestone 5: the overworld (first slice, 0.5.0)

The game now starts above ground, on the road south of the walled town of **Fenwold**. The dungeon is entered by the worn steps in a ruin east of the river ("the old cistern"). Going up from dungeon level 1 brings you back out at the ruin.

Names (Fenwold, Marta, Brother Aldous, Hobb, Old Wenna, the Tithe) are placeholders from the Tithe premise, which is still open. All text is our own.

## Map

- The overworld is dungeon level 0: a hand-made 48×20 map in `src/core/overworld.c`, kept like any other level when you leave it.
- Tiles: grass `"`, road `=`, brush `;`, trees `T`, river `~`, town and ruin walls `W`, timber house walls `H`, plank floor `.`, doors `+`, the cistern stair `>`.
- Flags: `F_TOWN` marks the inside of the walls (no wild animals spawn there), `F_INDOOR` marks roofed squares (ceiling instead of sky).
- The whole moor is on your map from the start, since you grew up there.
- **Always daylight.** There is no day/night cycle, as decided on 2026-12-01. The brief's night sky, moon and NPC schedules are not built.

## Movement and travel

- Trees and the river block movement but not sight. Bumping gives a message ("The trees grow too thick to pass", "You'd rather not swim").
- **Brush costs two turns a step**, so it is slower and hungrier than the road. Grass and road cost one.
- Hunger, healing and timers run as in the dungeon. Food can be bought at the inn.
- Only wild animals appear on the moor (jackal, newt, fox, coyote, gecko, giant rat, wolf, dingo), chosen with the same difficulty window as the dungeon at depth 0. *(Thinned in 0.6.1 after play-testing.)* Two start out on the moor. New ones arrive 1 time in 200 turns (the dungeon is 1 in 70), never more than three at once, always alone (no packs), and only on open ground at least six squares from the town walls and three from the road.

## Townsfolk and conversation

Four townsfolk, shown as `@` in their own colour: Marta at the inn, Brother Aldous at the shrine, Hobb at the gate, and Old Wenna in her cottage (the only one who wanders, and only around her cottage).

- **Walk into someone, or press Enter facing them,** to talk. They are never hostile, and `F` or `k` against them refuses without spending time.
- Talking takes no game time. The panel shows who you are talking to, their reply, and a numbered list of things you can say.
- **Press a number** to say that line, or move the pointer with **Up/Down** (Fn+F / Fn+X) and press **Enter**. **Esc** leaves. "Farewell." ends the conversation politely. *(Changed in 0.5.1: you used to type topics.)*
- Everyone can be asked their name and what they do. A word shown in gold in a reply opens a new line in the list. Lines you haven't said yet come first, in gold; lines you've already said follow in plain text; "Farewell." is always last.
- Two services, which stay at the top of the list once found: buying a ration at the inn (8 gold), and asking Brother Aldous to tend your wounds (10 gold heals you fully and cures food poisoning).

## Going home: the scroll of return (0.5.2)

Coming back to town is part of the loop: to buy food, get healed, and have things identified. Walking back up every level would be tedious, so:

- **Scroll of return** (our own scroll). Read it anywhere in the dungeon and you are taken to Fenwold, beside the shrine. A **gate** opens on the square where you read it.
- A matching gate stands in the street by the shrine. **Step into it** (or press Enter on it) and you come out on the dungeon gate, and both gates close. Stepping into the dungeon-side gate while it is open also takes you home.
- Only one gate at a time: reading another scroll closes the old one. Reading it on the moor just uses it up.
- Brother Aldous sells them for **25 gold** each (bought ones come identified). They also turn up as rare loot: weight 8 among the scrolls, about 1 scroll in 19, with an unidentified label like any other.
- Gold on the first levels comes in piles of 2 to 7, so a scroll costs a real share of what you find early on.

## Identification for a fee (0.5.2)

Old Wenna "remembers things". Once she mentions what you've **found**, the line "Can you tell me what this is? (15 gold)" opens an item prompt. She names the item fully (type, enchantment, curse state) and takes 15 gold, and the conversation carries on with her answer. Esc at the prompt costs nothing.

## Enter, in order

1. Pick up what's on your square.
2. Step through the gate you're standing on.
3. Take the stairs you're standing on.
4. Talk to the person you're facing.
5. Open the door you're facing.

## Rendering

- Ray casting is unchanged, except that a ray leaving the map outdoors runs to the horizon instead of hitting a wall.
- Above the horizon on outdoor squares: sky shading, clouds, a far mountain range with snow on the higher tops, nearer hills, and the sun to the south-east. All of it is procedural, from the view angle, so it turns with you.
- Ground: grass with blade noise, brush, a dirt road with stones, cart ruts and ragged grass edges, a rippling river with glints, and plank floors indoors.
- Walls: grey stone for the town and ruin walls, plaster and dark timber with knee braces and windows for houses, and plank doors in timber frames.
- Trees are drawn as billboards in three kinds (0.6.2): round-crowned broadleaf, pine (four drooping tiers on a short trunk, taller) and birch (a pale marked trunk under a small light crown). The kind comes from a fixed hash of the square, in stands of about 4×3 squares where pines lead or are rare, so the same tree is always the same. They are sorted far to near and depth-tested like the letters. They are inked with the same outline pass.
- New material ramps: sky, grass, dirt, water, leaf, plaster, mountain. The dungeon palettes are unchanged.
- Cost: the skyline is worked out once per screen column. Outdoors takes about 1.3 times as long as a dungeon frame (6 ms on a desktop CPU; under QEMU arm64, 81 ms against 63 ms).

## Not in this slice

- Shops with shopkeepers, temples and priests (Milestone 6), and quests.
- More towns, villages, shrines and dungeons; a larger map; an inn save point.
