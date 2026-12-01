# Milestone 0, step 2: licence, premise and title

Drafted 2026-12-01. The licence and the premise are your calls. Recommendations are marked.

---

## 1. Licence: A (derived from NetHack) or B (clean-room)

| | **A. Derived work under the NGPL** | **B. Clean-room reimplementation** |
|---|---|---|
| What we may do | Copy and adapt NetHack source, data tables and text directly | Study NetHack's mechanics and formulas, describe them in our own words, then write original code and data |
| Licence of our game | Has to be the NetHack General Public License, the whole game included | Anything you choose: MIT, GPL-3.0, or proprietary/commercial |
| Selling it / app stores | Allowed, but source must ship and anyone can redistribute. The NGPL is a niche licence and doesn't mix with GPL or most others | Unrestricted |
| Speed early on | Faster for systems that port cleanly (object tables, monster stats, prices) | Slower: every table and formula is re-derived and rewritten |
| How much NetHack code we'd actually reuse | **Less than it looks.** The renderer, input, movement (4-way, facing), UI and turn display are all new because of the raycaster. Reuse would be mostly data tables and formulas | (n/a) |
| Risks | Lock-in: you can never relicense. Mixing in any GPL library needs care | Must avoid copying NetHack's distinctive *text* (rumours, Oracle quotes, death messages, unique names). Mechanics and generic names ("jackal", "potion of healing") are fine |

**Recommendation: B.** The pixel raycaster has already removed most of what we could have reused, so A would mostly cost us licence freedom in exchange for copying data tables. Under B we still follow NetHack's formulas closely (citing file and function in our design notes) but write the code and tables ourselves. That keeps every option open, from open source to a paid release.

If you pick B, I'd suggest deciding the actual licence (MIT or GPL-3.0 are the usual choices) when the repo is created. Nothing in Milestone 0 depends on it.

---

## 2. Premise options (serious tone)

Each one has to justify a lone hero, permadeath, NetHack-style alignment and gods, several themed dungeons, an overworld, and an endgame.

### Option 1: The Tithe *(recommended)*
Every forty years the three gods of the Vale demand a **Tithe**: one living soul, sworn and sent alone into the deep places to carry back the **Ember** that keeps the Vale's hearths lit. Over generations the Ember has been broken and its shards scattered through the ruins of the old empire that once stole it. You are this generation's Tithe.

- **Lone hero:** the oath binds one person. Hirelings and companions break the rite, so the townsfolk won't follow you below.
- **Permadeath:** the gods take one Tithe each time. If you fall, the next generation sends another (bones files fit this perfectly).
- **Alignment and gods:** you swear to one of three gods at the start: the **Warden** (law, order), the **Wanderer** (balance) or the **Hollow** (chaos, hunger). Prayer, altars, sacrifice and luck all follow from that.
- **Multiple dungeons:** each shard lies in a different ruin: a flooded cistern-city, a mine where something still digs, a monastery of the old empire, a barrow-field, and a tower that is mostly below ground.
- **Endgame:** with the shards gathered you must take the Ember to the god you swore to. On the way you learn that each god wants it for something different, and that the empire may not have *stolen* it at all. Your alignment decides the ending.
- **Why it fits:** it explains why the town treats you as already half-dead, and serious tone comes naturally.

### Option 2: Writ of Exile
You were condemned for a crime you may or may not have committed. Instead of hanging, the magistrate offers the old **Writ**: walk the Barrow Roads alone and recover the five **Seals** stolen from the cathedral vaults. Bring them back and you are pardoned. The gods witness the Writ and judge how you carry it out.

- **Lone hero:** exiles walk alone by law, and anyone aiding an exile shares the sentence.
- **Permadeath:** the Writ is offered once.
- **Alignment:** how you behave (honest trading, mercy, theft, murder) is weighed by the cathedral's three saints, which works neatly with Ultima-style virtues.
- **Dungeons:** five Seals held by five thieves' strongholds, each a different kind of place.
- **Endgame:** the Seals unlock what the cathedral itself buried. Your crime may have been framed to send someone exactly like you.
- **Trade-off:** strong personal hook, but the hero gets a fixed backstory, which sits less well with NetHack's free choice of class.

### Option 3: The Dimming
The sun has been rising later and weaker for eleven years. Scholars trace the cause to the **Lamp-Wells**, shafts the ancients sank to drink light from below, which have begun to drink it back. You are a **Lamplighter**, one of an order sworn to descend the wells one at a time, since the wells darken further for every soul that enters.

- **Lone hero:** a mechanical reason: the more people go down, the darker it gets.
- **Permadeath:** your lamp is your life. Light is a resource throughout, which fits torches, light radius and the day/night cycle well.
- **Alignment:** three factions argue over the fix (seal the wells, feed them, or follow them down) under three gods of dawn, dusk and deep.
- **Dungeons:** each well opens into a different underworld.
- **Endgame:** the bottom of the deepest well.
- **Trade-off:** the most original idea and ties into lighting systems, but daylight getting shorter has to be shown in the overworld, which adds work to Milestone 5.

### Option 4: The Seals *(from an earlier draft, kept as an alternative)*
Long ago the three gods buried a fourth, the one who would not die, beneath the land and pinned it with seals. Each seal lies at the bottom of an old holy place. The seals are cracking, and the dead god's dreams are leaking up as monsters.

- **Lone hero:** only one oath-sworn soul may walk the seal-paths at a time, because each extra living soul below feeds the sleeper.
- **Permadeath:** your god takes back your oath and swears in the next warden. Bones become past wardens' remains.
- **Alignment:** Warden (restore the seals), Balance (bind the sleeper but use its power) and Unbinding (secretly free it and take its place).
- **Dungeons:** one per seal, visitable in any order: flooded monastery, dwarven delving with a town, a mechanism scriptorium for the puzzle levels, a buried necropolis, a forest barrow.
- **Endgame:** reseal, destroy or free the sleeper. Your god blesses some choices and not others, which gives three endings.
- **Trade-off:** the strongest tie between gods and plot, but "fallen god in a tomb" is familiar, so the writing has to carry it. It overlaps a lot with Option 1. The two could merge (the Ember is what keeps the sleeper bound).

---

## 3. Title ideas

These fit Option 1 first, then work generally. A quick web check covered only the earlier draft's names (marked). It isn't a trademark search, so I'll check your shortlist properly.

- **Tithe**
- **Ember of the Vale**
- **Barrowdeep**
- **The Last Hearth**
- **Underwrit** (fits Option 2)
- **Lamplighter** (fits Option 3)
- **Ashen Tithe**
- **Deepward**
- **Oathdeep** (Option 4). Checked: no game with this name. The board game *Oathsworn: Into the Deepwood* is close but distinct.
- **Barrowlight** (Options 1 or 4). Checked: no game with this exact name.
- **Sevenfold Seal** (Option 4). Checked: clear, but it fixes the count at seven dungeons.
- ~~Sealwarden~~. Checked: too close to the existing *Sea Warden*, so avoid it.

My pick: **Tithe**. It's short, it fits on a 320-pixel title screen, and the premise sits in the word.
