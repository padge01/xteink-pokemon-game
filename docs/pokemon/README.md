# Pokémon on your X3 or X4

Read books to travel across Kanto. Reading time moves you along the map, gives your party XP and brings wild Pokémon, trainers and supplies. You play the battles when you want to. Nothing expires if you skip a day.

You need an Xteink X3 or X4 running CrossInk, plus two release files:

- `firmware-x3-x4.bin`
- `pokemon-sd-pack-v1.zip`

`SHA256SUMS.txt` lists the checksum for each file.

## Install

1. Turn the reader off, remove the SD card and put it in your computer. Back up the hidden `.crosspoint` folder. It holds your saves and reading progress.
2. Extract `pokemon-sd-pack-v1.zip` to the top level of the card. Check that `/pokemon/ui/font.bmp` exists. If you see `/pokemon/pokemon/`, move the inner folder up one level.
3. Copy `firmware-x3-x4.bin` to the card, put the card back and turn the reader on.
4. Go to **Settings > System > SD Card Firmware Update**, choose the file and confirm. Leave the reader on until it finishes.
5. Open **Pokémon** from Home.

The same firmware works on the X3 and the X4. Don't use it on the X4 Pro or X4 Classic. If an update goes wrong, see [recovery](../user-guide.md#7-troubleshooting-issues--escaping-bootloop) and [USB installation](../installation.md).

If you see “Copy /pokemon to SD card.”, the pack is missing or in the wrong folder.

## Coming from v0.1

The game finds your v0.1 save the first time you open it. Choose **CONTINUE (v0.1 SAVE)** to bring over your Pokémon, nicknames, XP, Pokédex, evolution stones and reading time. Imported teams start in Pallet Town with fresh supplies; high-level teams will breeze through the early Gyms.

The old save files are only read, never changed. To go back, reinstall v0.1 and it opens the old save. Progress made in the new version doesn't transfer back. If you choose **NEW GAME**, the new save takes over and the import is no longer offered.

## Reading credit

- Turn a page in an EPUB, TXT or XTC book to start the clock. Each turn counts up to five minutes, so a book left open stops earning.
- Every minute is one step on the map. Every two minutes give each party member 1 XP.
- Wild Pokémon are checked every 10 minutes (50% chance, guaranteed by 30 minutes).
- On routes, 42 classic Red/Blue trainers appear every 30 minutes in order. Skipping a trainer keeps them undefeated so you can meet them again later; beating one permanently marks them defeated and drops a supply item. After becoming Champion, cleared routes and Cerulean Cave spawn repeatable Lv55–75 rematches.
- Supplies are checked every 30 minutes (50% Ball, 40% Medicine including **Revive** and **Full Heal**). Evolution stones roll every 60 minutes with pity protection. Balls and medicine scale up at 3, 6 and 8 badges. Beating a Gym Leader, League member or route trainer also pays supplies.
- Reading before you choose a starter still counts.

Progress saves when you leave the book or the reader sleeps.

## Playing (Town vs Route)

The Hub changes naturally depending on whether you are in a town or on a route:

| Context | Rows |
| --- | --- |
| **In a town** | **<TOWN> GYM** (or **POKéMON LEAGUE** at Indigo Plateau) when ready to challenge or rematch, **POKéMON CENTER** only when your party needs healing, **PC BOX**, and any waiting wild Pokémon. |
| **On a route** | Waiting **WILD POKéMON** and **TRAINER** encounters, plus **STAY ON ROUTE** / **WALK TO <NEXT>**. |
| **Always available** | **TOWN MAP** (inspect Kanto & Fly), **POKéMON** (party, stats, moves, evolve), **POKéDEX** (`XX/151`), **ITEM** (Balls, Medicine incl. Revive & Full Heal, Stones), **TRAINER CARD** (2×4 Kanto Badges, reading time, trainer count, zero spoilers), and **OPTIONS** (Sleep Card, 3 Save Slots, and PC Box shortcut on routes). |

A catch joins your party, or goes to the PC when the party is full. The PC holds 151. If both are full you can't throw a ball until you release one. Releasing is permanent, but your Pokédex keeps the entry.

## Save files & manual SD backup

All saves live in the hidden `.crosspoint` folder on your SD card:

- Active slot marker: `/.crosspoint/pokemon-slot` (`0`, `1`, or `2`)
- **Slot 1**: `/.crosspoint/pokemon-save-a.bin` & `/.crosspoint/pokemon-save-b.bin` (also seamlessly upgrades existing `PKSV` v1 saves)
- **Slot 2**: `/.crosspoint/pokemon-save2-a.bin` & `/.crosspoint/pokemon-save2-b.bin`
- **Slot 3**: `/.crosspoint/pokemon-save3-a.bin` & `/.crosspoint/pokemon-save3-b.bin`
- **Sleep Card flag**: `/.crosspoint/pokemon-sleep`
- **Legacy v0.1 (read-only)**: `/.crosspoint/pokemon-a.bin` & `/.crosspoint/pokemon-b.bin`

## Controls

The X3 and X4 use the same buttons. The labels at the bottom of the screen follow your front button mapping.

| Button | Action |
| --- | --- |
| **Back** | Go back. In battle, pause and save. |
| **Select** | Choose the marked row. |
| **Prev**, **Next** | Move one row. On a Pokédex card, go to another caught species. |
| Side buttons | Same as Prev and Next. In the Pokédex list and PC Box, jump a page. |

For how it's built, the save format and hardware checks, see the [architecture notes](architecture.md).
