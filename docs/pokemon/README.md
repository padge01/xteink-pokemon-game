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

The game finds your v0.1 save the first time you open it. Choose **CONTINUE (v0.1 SAVE)** to bring over your Pokémon, nicknames, XP, Pokédex, evolution stones and reading time. You start at Pallet Town with fresh supplies.

The old save files are only read, never changed. To go back, reinstall v0.1 and it opens the old save. Progress made in the new version doesn't transfer back. If you choose **NEW GAME**, the new save takes over and the import is no longer offered.

## Reading credit

- Turn a page in an EPUB, TXT or XTC book to start the clock. Each turn counts up to five minutes, so a book left open stops earning.
- Every minute is one step on the map. Every two minutes give each party member 1 XP.
- Wild Pokémon can appear every 15 minutes and trainers every 30 on routes.
- Every hour can bring a ball, medicine or an evolution item. The balls and medicine get better at 3, 6 and 8 badges. Beating a Gym Leader or League member also pays supplies, including in rematches.
- Reading before you choose a starter still counts.

Progress saves when you leave the book or the reader sleeps.

## Playing

| Hub row | What it does |
| --- | --- |
| **WILD POKéMON**, **TRAINER** | Battles waiting for you. Leave one with Back and **RESUME BATTLE** replaces these rows. |
| **TOWN MAP** | Fly to places you have visited, camp, or carry on walking. |
| **POKéMON** | See stats and moves, change your lead, learn moves, evolve, or send a Pokémon to the PC. |
| **POKéDEX** | All 151 species. A ball marks the ones you've caught. Select one to open its card. |
| **ITEM** | Use medicine and evolution items. |
| **GYMS** | Challenge the leader of the town you're in, then the League at Indigo Plateau. |
| **PC BOX** | Withdraw, swap or release Pokémon. |
| **SLEEP CARD** | Show your lead, location, badges and Pokédex count while the reader sleeps. Quick Resume keeps your page instead. |

A catch joins your party, or goes to the PC when the party is full. The PC holds 151. If both are full you can't throw a ball until you release one. Releasing is permanent, but your Pokédex keeps the entry.

## Controls

The X3 and X4 use the same buttons. The labels at the bottom of the screen follow your front button mapping.

| Button | Action |
| --- | --- |
| **Back** | Go back. In battle, pause and save. |
| **Select** | Choose the marked row. |
| **Prev**, **Next** | Move one row. On a Pokédex card, go to another caught species. |
| Side buttons | Same as Prev and Next. In the Pokédex list, jump a page. |

For how it's built, the save format and hardware checks, see the [architecture notes](architecture.md).
