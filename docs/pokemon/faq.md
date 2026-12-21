# FAQ & Troubleshooting

### Will installing this erase my books, fonts, or reading progress?
No. Flashing firmware does not touch your microSD card, and merging the `pokemon/` folder leaves your books, sleep covers, settings, and `.crosspoint/` reading progress alone. Just make sure you never format the card or replace existing folders.

### Does leaving my e-reader open count as reading?
No. Only active reading with real page turns in EPUB, TXT, or XTC books counts. Leaving a book sitting open stops earning steps and XP after a few minutes.

### Can I catch all 151 Pokémon without trading?
Yes. You can claim the other starters as Pokémon Yellow gifts, evolve trade-only Pokémon using Link Cables found while reading, and encounter all five Legendaries (Zapdos, Articuno, Moltres, Mewtwo, and Mew) in their classic locations.

### Do I lose progress if I skip reading for a few days?
No. Nothing expires or punishes you for taking a break.

### Which Home dashboards show the live Pokémon bar?
The live partner strip appears on CrossInk's **Dashboard**, **Lyra**, **Lyra 3 Covers**, and **RoundedRaff** themes. Other themes still work normally, and you can always open Pokémon from the menu.

### Can I switch back to regular CrossInk later?
Yes. Flash standard CrossInk anytime through **Settings → System → SD Card Firmware Update**. Your Pokémon saves stay safely in `.crosspoint/` if you ever come back.

### What about X4 Classic, X4 Pro, or Seeed Sticky?
Not yet. The X3 and X4 share one ESP32-C3 binary, while the X4 Classic, X4 Pro, and Sticky use an ESP32-S3 chip (and touch screens on the Pro/Sticky). Support may come in a future update.

### I see "Copy /pokemon to SD card." when I open Pokémon.
Check your microSD card on a computer:
- Make sure you extracted the ZIP (do not copy the `.zip` file itself).
- Make sure the folder is directly at the root as `/pokemon/ui/font.bmp` (not nested inside `/pokemon/pokemon/`).

### My X3 won't show up over USB-C.
The X3 installs over **microSD card**, not USB-C. If you are already on CrossInk, copy `firmware-x3-x4.bin` to the SD card root and use **Settings → System → SD Card Firmware Update**. If you are still on stock X3 firmware, install CrossInk once via [Inky Flash Tools](https://inky.crossink.dev/#flash-tools) using the **I have a locked device** SD card `update.bin` route first.
