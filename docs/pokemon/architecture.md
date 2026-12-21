# Pokémon v1 architecture

The optional build opens the adventure from Home. Players should start with the [player guide](README.md). See [Player readiness](#player-readiness) for supplies, releasing Pokémon, the Pokédex index and the latest measurements. See [Slice 4](#slice-4--yellow-pack-and-sleep-card) for the complete SD pack, sleep card and release checks. See [Slice 3B](#slice-3b--gameplay-and-collection) for battles, travel and collection management and [Slice 3A](#slice-3a--opening-flow-and-adventure-hub) for the opening flow and SD layout. Earlier sections record the implementation gates and measurements for each slice.

## Where code belongs

1. **Rules and data in `lib/Pokemon/`**. Keep the rules deterministic and host-testable. Pass in elapsed time, input events and randomness explicitly. Keep rendering, SD access, Arduino and CrossInk settings out of this library. Slice 0 defines just the species limit and evolution-item IDs needed by the art paths.
2. **Integration and persistence in `src/pokemon/`**. `PokemonHooks.h` is the only entry point from CrossInk. The service owns the active session and applies rules. Its store validates and writes version 1 of `PKSV`. A separate, read-only importer decodes v0.1 `PKV2` into the current model. Prefer a valid current save, preserve the original, validate the converted state before committing it and verify the new save by reading it back. Repeating an import must never duplicate progress or overwrite a newer save.
3. **Screens in `src/activities/pokemon/`**. Give each screen a small activity. Use the activity manager for navigation and lifetime, logical buttons for input, and the render lock for display state. Shared SD paths and bitmap drawing live in `src/components/pokemon/`. Screens ask the service to change game state and never interpret save bytes.

## CrossInk boundary

Guard every integration include, action, hook call and product implementation with `#if defined(CROSSINK_ENABLE_POKEMON)`. Leave the flag undefined in stock builds. Only `pokemon-x3`, `pokemon-simulator-X3` and `pokemon-simulator-X4` opt in. The product flag selects the version label. Keep Home integration to the menu and factory callback. Keep stock themes, stock sleep artwork, reader cache formats and `CrossPointSettings` independent.

EPUB, TXT and XTC report entry, accepted page turns, polling, exit and flush before a restart that bypasses exit. A borrowed book path expires when the hook returns. The activity manager calls the sleep hook with the render lock held. Polling stays silent. Page turns never write to SD. Sleep and exit can both occur for one session.

Stock output must stay byte-for-byte unchanged for identical build inputs. The translation scanner sees references inside inactive preprocessor guards, so stock generation excludes `STR_POKEMON*` from IDs, glyph sets, strings and source hashes. Test the generated files against the stock baseline. Compare the linked sizes and check the stock ELF with `nm -C`. Firmware built from different Git revisions embeds different provenance.

## SD artwork

The base pack generators convert user-supplied art. The packaging tool checks 614 one-bit BMPs and their dimensions. The artwork stays on SD and is never linked into firmware.

| Source under `/pokemon/` | Dimensions | Contents |
| --- | --- | --- |
| `sprites/NNN.bmp`, `heroes/NNN.bmp` | 40 × 30, 120 × 90 | Species 001–151 |
| `pokedex/portrait/NNN.bmp`, `pokedex/landscape/NNN.bmp` | 472 × 708, 288 × 432 | Cards for the current orientation |
| `items/*.bmp`, `heroes/items/*.bmp` | 32 × 32, 64 × 64 | Five evolution stones |

The original artwork check was replaced in Slice 3A. Screens share one decoder and open one file at a time.

## Slice gates

| Slice | Deliverable | Gate before moving on |
| --- | --- | --- |
| 0 · Clean base | Build profiles, hook boundary, SD art check | Build stock and product firmware and simulators sequentially. Verify stock isolation, formatting, native art tests, translations, real sprites, card toggle, Back and missing art. |
| 1 · Rules and data | Generated species data and pure progression rules | Regeneration is deterministic. Host tests cover ID bounds, progression thresholds and evolution cases without device dependencies. |
| 2 · Service and saves | Reading session service, `PKSV` v1 store and standalone v0.1 importer | Test corrupt and interrupted writes, unsupported versions, import retries and equivalent event traces across EPUB, TXT and XTC. Preserve the last valid save. |
| 3 · Collection screens | Starter selection, party, storage and Pokédex | Navigate each flow with buttons in both orientations. Verify state after reopening and graceful fallback with incomplete art. |
| 4 · Device validation and release | Complete reading and collection loop on X3 | Check sleep, restart, SD removal and recovery, heap and stack headroom, OTA fit and archive contents. Recheck the stock build and the reader smoke test. |

## Slice 1A rules and data

The optional builds generate seven private headers under each environment's build directory. The native `pokemon_rules` target builds the same sources as C++17 with exceptions disabled. Generated arrays have static storage. Callers borrow immutable views and own the small map position, caught bits and random source. The art check remains the only Pokémon screen in this slice. Linker garbage collection can discard tables until the game calls these APIs.

- Pass the number of consecutive first wins as `battleProgress`. The eight gyms, four League members and Blue are indexed 1 through 13. Rematches do not advance that count. Use `gymTeamLevel(gymIndex, slot, battleProgress)` with a zero-based slot after any starter-specific substitution. It returns the original level through win 12 and the rematch level from win 13 onward.
- One reading minute advances one step. Exact arrivals include Pewter at 300 minutes, Cerulean at 630 and Indigo at 3,000. A closed gym stores up to the next route's length. Call `applyBankedStepsAfterGymWin` with the updated win count. A full bank can reach the next town immediately.
- Fly to an earlier area to camp or return to the furthest visited main-path area to resume. Changing areas resets partial route steps. Camp stops movement while the service continues to schedule encounter rolls. Area 26 is a separate Fly destination after win 13. The main-path frontier stops at area 25.
- Roll wild encounters with a callback returning an integer in `[0, upperExclusive)`. Towns borrow an adjacent route's ordinary pool. Each bird and Mewtwo gets a one-in-ten chance only in its own area. Once species 1 through 150 are caught, Mew takes priority until caught.
- The shelf CSVs used some later-generation values. Species types, base stats and move parameters were checked against the Gen 1 data in [@pkmn/dex 0.11.3](https://www.npmjs.com/package/@pkmn/dex/v/0.11.3). The [Gen 1 type chart](https://pokemondb.net/type/old) has 15 types. The simplified EV yields remain separate. Move power zero includes special damage rules such as fixed damage. Accuracy zero means no accuracy check. Ailment chance zero on a status move with a named ailment means apply on a successful hit. Use the move ID for effects outside the ailment fields.

For native verification, build `PokemonDataTest`, `PokemonTypeChartTest`, `PokemonKantoMapTest` and `PokemonArtPathTest`, then run `ctest -R Pokemon --output-on-failure` from the test build directory. Run CMake and PlatformIO sequentially to avoid concurrent translation generation.

## Slice 0 and Slice 1A measurements

Measured on Linux with pioarduino 6.1.19 and SDK `f588436f25c2`. All figures are bytes. The OTA check uses the complete image, including padding and headers, against either 6,553,600-byte app slot in `partitions.csv`.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `4eefdc6c27` default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Slice 0 and 1A default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Slice 0 and 1A pokemon-x3 | 6,190,293 | 76,836 | 6,205,024 | 348,576 |

Slice 1A matched both Slice 0 sizes. The X3 map object contains the 2,880-byte bitmap in read-only data. The linked image omits it until a screen uses the map. Both stock `default` and `simulator` had zero Pokémon symbols and no generated Pokémon headers. All seven generated headers matched byte for byte between the host and the three product builds.

The product adds 4,310 bytes of linked flash and 16 bytes of static RAM. The activity allocation is 540 bytes on C3, excluding the five HAL file wrappers and renderer scratch space. These are build measurements. Free heap, largest block and task stack margin still need to be measured on hardware.

The stock and base builds produced identical translation files and identical sorted symbol listings from `nm -C -S --size-sort`, with zero Pokémon symbols. The two firmware images differ in build timestamps, revision and merged string references, assertion line numbers and image digests. Their sizes match.

Use `uvx --from "pioarduino==6.1.19" pio run -e <environment>` for each of `default`, `pokemon-x3`, `pokemon-simulator-X3`, `pokemon-simulator-X4` and `simulator` in that order. Run translation generation and CMake configuration separately from PlatformIO because they can regenerate translation files.

On a physical X3, boot the product build with the SD pack, select Pokémon and check 001, 004, 007 and 025. Toggle twice, exit and reopen. Repeat after powering down and removing the pack. Expect “Copy /pokemon to SD card.” and a working Back button. Read and turn pages in all three formats, then sleep and wake. Check serial logs for storage errors or restarts. No reader cache reset is needed.

## Slice 1B progression and battles

The rules now cover reading credit, party and PC records, encounter queues, move choices, evolution and battles through the League and rematches. Device builds still open the Slice 0 artwork check. No reader hook writes game data yet.

### Slice 2 service and save contract

- Keep one `PokemonTracker` across books. Call `beginSession` on entry, `pageTurn` on accepted turns, `poll` on reader ticks and `endSession` on sleep or exit. Supply monotonic wrapping milliseconds. The first turn opens a five-minute window. Turns less than a second apart do not extend it. A late poll counts just the active part. End closes the window once and keeps sub-minute credit in memory.
- Pass each returned minute delta once to `applyCreditedMinutes`. Persist `bankedMinutes` even when `starterSpeciesId == 0`. `startNewGame` rolls gender from the species table and consumes that bank. Keep a dirty state for delayed writes and retries. Reapplying a delta after an SD error would duplicate progress. Pass a valid `RandomSource` with exclusive upper bounds. The service owns any PRNG state needed for reproducible future draws.
- Each minute advances one map step. Each pair of minutes grants every party member 1 XP. Rolls use the cumulative reading clock. Wild checks run every 15 minutes and road checks every 30 on eligible routes. Each succeeds two times in five and is guaranteed after three misses. Hourly drops independently check for a ball (3/5), potion (2/5) and evolution item (1/10, guaranteed after nine misses). When a party or PC member can evolve into an uncaught species with an item, three quarters of those item draws select from the items needed. The remaining draws use the full six-item pool.
- Store XP and validate the level against `xpRequired`, including the level 100 cap. Moves contain remaining PP. Pending choices are bits indexed by learnset position. Resolve them in order before evolving. Pass a party slot and optional stone to `evolvePokemon` to confirm evolution. Nicknames hold up to 32 bytes plus a terminator. Empty means use the species name.
- Encode `PKSV` fields explicitly. Validate IDs, counts, move and PP bounds, HP, gender, map, progress, queue counters and battle invariants before exposing the state. The party has six slots and the PC has 151. Handle importer capacity errors before writing. Never truncate the source save. The bag uses the generated item IDs directly.
- Bind one `PokemonBattleSession` to the validated state. Starting a wild or road battle consumes the selected queue entry. Save the party, bag and complete `savedBattle` together. Both combatants, the roster, slots, participant mask and escape attempts survive pause. Rebind after load and call `resume` without rolling a new opponent. Reading still grants XP during a pause and skips town healing. A completed battle clears its snapshot.
- Each foe awards XP once. Scale the level-adjusted award by 55%, multiply by 3/2 for trainers, divide by the number of participants and round once to the nearest integer with a minimum of one per fighter. A catch pays the same as a wild knockout. Loss keeps previous awards and returns the party to a town. `battleProgress` records the furthest win. `gauntletRound` selects the next League opponent and resets on loss, forfeit or victory over Blue. After win 13, gyms and the League use rematch levels and new road opponents are level 55–75.

### Slice 1B verification

All 101 Pokémon CTests passed. They include the previous 22, four tracker cases, ten progression cases, 48 battle cases and 17 session cases. Build the four earlier native executables plus `PokemonTrackerTest`, `PokemonGameTest`, `PokemonBattleTest` and `PokemonBattleSessionTest`. Run `ctest -R Pokemon --output-on-failure` in the test build directory.

A C3 size probe with the RISC-V 14.2.0 toolchain measured 9,820 bytes for `PokemonState`, including 9,062 for the PC and 200 for `SavedBattle`. Each record is 60 bytes. The tracker is 16 bytes and the session is 12 bytes. Keep state off the task stack. The largest individual rules frame reported by a separate C++17 `-Os -fstack-usage` compile was 144 bytes. This excludes callers, callbacks and nested frames.

| Slice 1B build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `default` | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| `pokemon-x3` | 6,190,293 | 76,836 | 6,205,024 | 348,576 |

Both builds matched Slice 1A. Stock flash and static RAM changed by zero bytes from `4eefdc6c27`. The product adds 4,310 bytes of linked flash and 16 bytes of static RAM relative to stock. The linker discards unreferenced gameplay code until the service uses it. Remeasure when connecting that service.

All five sequential builds passed with pioarduino 6.1.19 in the order `default`, `pokemon-x3`, `simulator`, `pokemon-simulator-X3` and `pokemon-simulator-X4`. Both stock executables had zero Pokémon symbols under `nm -C`. All seven generated headers matched the host in each product build.

Use the physical X3 artwork and reader checks above for this slice. Once the service is connected, verify pre-starter banking, sleep followed by exit, and resuming a charged move with zero remaining PP. Measure free heap, largest block and task stack margin with the PC full. No reader cache reset is needed.

## Slice 2 · Reader service and SD saves

`PokemonHooks` forwards wrapping millisecond samples to one `pokemonService()`.
EPUB, TXT and XTC share its tracker and fractional minutes. The first reader
entry or UI query loads state. Page turns and polls only update memory. On
flush the service polls once more. Sleep and exit end a session once. If
loading failed, the service retains unapplied minutes until it can load.
Once applied, a dirty snapshot can be retried with `flush()` without rolling
events again. Unsaved progress and fractional minutes do not survive a reset.

The [save format](../file-formats.md#pokémon-saves-optional-builds) stores the
PRNG state and all active records. The store selects the highest valid
generation and falls back on malformed payloads as well as damaged files.
It checks both slots for changes before writing the inactive one, syncs,
closes, then reopens and verifies length, generation and CRC. A read error
or a future version blocks replacement. Generation never wraps.

### Slice 3 integration

- Use the service from the foreground task. Check `state()` for a load failure
  before offering a new game. A pre-starter bank leaves `hasActiveSave()`
  false so the player can still choose a legacy save. Only request the
  legacy preview when opening that choice. The reader never imports automatically.
- Preview uses the highest valid legacy sequence. Conversion retains XP, gender,
  nicknames, the Pokédex, reading minutes and stones. It generates IVs,
  level-appropriate moves, full HP and PP, 10 Poké Balls and two Potions at
  Pallet Town. Legacy event notices and record flags have no v1 counterparts.
  If the original starter was released, the first caught starter in dex order
  determines the rival's team. Oversized collections and stone counts above
  255 fail before conversion. Any additional banked reading advances the game
  after conversion.
- Starting, importing and pausing flush immediately. If an SD write fails,
  check `dirty()` and retry `flush()`. Other accepted actions mark state
  dirty. Flush at screen boundaries. `pendingEventCount()` counts queued
  opponents, individual party move choices and one available evolution per
  party member once its move choices are resolved.
- The battle session borrows the live state. On reopening a saved battle,
  call `resumeBattle()` before accepting actions. `battlePhase()` distinguishes
  a forced switch. A paused battle can be forfeited without resuming.
  Home still launches the artwork check.

### Slice 2 verification

All 125 Pokémon CTests passed, including five save codec cases, four importer
cases, seven store cases and eight service cases. Build `PokemonSaveCodecTest`,
`PokemonLegacyImportTest`, `PokemonStoreTest` and `PokemonServiceTest` alongside
the Slice 1B targets, then run `ctest -R Pokemon --output-on-failure`. The
192-byte PKV2 fixture is a female level 5 Squirtle with 52 XP. The hook tests
use the real entry points, a wrapping host clock and a fault-injecting SD stub.

All five builds passed sequentially in the order `default`, `pokemon-x3`,
`simulator`, `pokemon-simulator-X3`, `pokemon-simulator-X4`. Both stock
executables had zero Pokémon symbols under `nm -C` and no generated
Pokémon headers. All seven generated tables in each product build matched
the host byte for byte.

The Linux builds used pioarduino 6.1.19, SDK `f588436f25c2` and a 6,553,600-byte
OTA slot. All sizes are bytes. Headroom uses the complete image.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `default` | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| `pokemon-x3` | 6,221,039 | 76,932 | 6,235,760 | 317,840 |

Stock flash and static RAM changed by zero bytes. The product adds 35,056
bytes of linked flash and 112 bytes of static RAM over stock. Relative to
Slice 1B the increases are 30,746 and 96 bytes. The X3 ELF includes the
tracker, reading progression, codec and store. The linker still discards
legacy conversion and battle actions until screens call them. Remeasure
after Slice 3.

The service occupies 76 bytes of static storage on C3. Its heap state is
9,820 bytes. One temporary 10,240-byte allocation serves both files and
verification, so the two allocations together need 20,060 bytes plus
allocator and HAL overhead. A full collection, both full queues and a
six-foe battle encode to 9,506 bytes. A separate RISC-V GCC 14.2.0
`-fstack-usage` compile measured individual frames up to 160 bytes for
legacy conversion, 112 for the store, 96 for service actions and 80 for the
codec. These exclude callers, nested functions and the SD driver.

On a physical X3, back up the card and use a test copy. Confirm Home still
opens the artwork check. Turn a page and read for at least a minute in each
format. Check that a turn does not cause a write, exiting alternates slots
and sleep followed by exit creates just one generation. Restart with the
newest slot truncated and verify the next save continues from the older
bank. Use a write-protected or failing test card to check serial errors and
retry while powered. Confirm both legacy file hashes remain unchanged.
Measure free heap, largest free block and task stack margin during sleep
with a full PC and a paused battle. No EPUB cache reset is needed.

## Slice 3A · Opening flow and adventure Hub

Home launches the Hub through `PokemonHooks`. A 48-byte label holds the
pending count, refreshed on Home entry and when Pokémon returns. The first
query can load the service's existing state. Redrawing Home does no Pokémon
SD work. The line icon is a guarded 24 × 24 launcher symbol. Themes that
use text menus keep their text layout. Cover Grid adds a tab after Settings
and retains its existing PSRAM requirement.

The adventure uses portrait coordinates and restores the incoming orientation
on exit. Its root owns the decoder and tiles for the lifetime of the screens
above it. It checks the original Charmander hero before offering a save flow.
Only a game without an active starter requests the read-only legacy preview.
Continue converts and saves. New Game walks through Oak, the four starters and
the nickname choice. Back unwinds one choice at a time. Completing a save
unwinds the opening activities to the Hub. A failed write retries the dirty
state without rerolling the starter or importing twice.

The Hub shows current route progress, lead HP, basic balls and potions.
A paused battle takes priority over queued rows. Otherwise each nonempty
queue gets a separate count above the six permanent choices. The Pokédex
cycles through caught cards. Slice 3B connects the remaining rows to playable screens.

### Optional SD artwork

Start with a **copy** of the original 614 BMPs. Run the following offline
with Pillow installed. The output argument is the folder named `pokemon`
itself. Its contents belong under `/pokemon/` on the card.

```sh
python scripts/generate_pokemon_ui_art.py --source "$LOCAL_STUDY" --output "$SD_COPY/pokemon"
```

The study layout uses `refs/{font.data,font_extra.data,charmap.asm,gym,gymblocks,map,prof.oak.data,api-ball}`
and optional local front and back files in `refs` and `v7/refs`. Numbered
`fronts/NNN.png`, `backs/NNN.png` and PokeAPI `items/<slug>.png` can supplement
or override those inputs. No source downloads are performed. The supplied
study produced 21 additional BMPs including back views 004 and 006 and the
ball item. The original manifest covers the base pack only.

| Optional path under `/pokemon/` | Use |
| --- | --- |
| `ui/font.bmp`, `ui/frame.bmp` | 128 × 56 atlas of 8 × 8 glyphs and a 48 × 8 border strip |
| `ui/oak.bmp`, `ui/pokeball.bmp`, `ui/table*.bmp` | Welcome and two lab widths |
| `ui/NNN-{3,4,5}.bmp` | Front views enlarged before Bayer dithering to keep dots one pixel wide |
| `backs/NNN.bmp`, `items/<slug>.bmp` | Back views and inventory art for later screens |

Each draw closes its file before the next one opens. A packed input row and
a decoded row occupy 192 bytes in the activity. The glyph and border caches
use 896 and 48 bytes respectively. The only large image buffer is the
renderer framebuffer. The legacy pack uses built-in UI fonts, double
rectangles, Pikachu in the welcome and the four small portraits in the lab.
Missing optional front variants use the original hero at a fitting integer
scale. No optional pack, font or character bitmaps are linked into the firmware.

### Slice 3A verification

All 134 selected Debug CTests passed, including 126 Pokémon tests, both
I18n tests and six language tests. The integration tool now uses production
cache packing. Its old benchmark flag kept English-identical strings in
the 64 KiB cache and failed the Bulgarian install. No firmware cache or
language limits changed.

All five PlatformIO builds passed sequentially. Both stock executables
had zero Pokémon symbols under `nm -C`. All three stock translation files
matched `891e0f1d2` byte for byte. The X3 and X4 simulator checks covered
the Squirtle fixture, new game, all four choices, nickname prompt, Hub,
queued and paused encounters, cards, the 614-BMP pack and missing pack.
The X3 keyboard test saved a nickname and checked it after a restart.
A separate local X4 Classic simulation exercised the PSRAM-only Cover Grid
tab. The seven other themes launched on the X3 simulator.

Measured on Linux with pioarduino 6.1.19, SDK `f588436f25c2` and the
6,553,600-byte app slot. All figures are bytes. Headroom uses the final
image including headers and padding.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `default` | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| `pokemon-x3` | 6,243,169 | 77,116 | 6,257,888 | 295,712 |

The product adds 57,186 linked flash bytes and 296 static RAM bytes over
stock. C3 debug information reports 1,648 bytes for the Hub including its
1,504-byte UI. The legacy choice, welcome, starter and nickname activities
add 156, 140, 140 and 144 bytes. The existing keyboard adds 2,096 bytes
while open. The deepest path therefore holds 4,324 bytes of activity objects
on the heap. They must survive between frames and return callbacks. This
excludes allocator overhead, activity strings, the existing Home and service
state, and transient SD work.

The largest individual stack adjustment in the C3 disassembly of
the Pokémon activities and components was 224 bytes in the starter screen.
This excludes callers, nested functions and the SD driver. Free heap and
task stack margins still require hardware measurements.

On a physical X3 or X4 use a spare card with a copy of the pack. Verify the
legacy preview and Continue, compare the original save hash, then start from
a separate empty test save. Cycle all four starters, back out, enter a
nickname and reopen the game. Check HP, route minutes, caught cards and
mapped buttons. Repeat with the unmodified legacy pack and with the pack
removed. Check serial logs for SD errors, free heap, largest block and
render stack margin. No EPUB cache reset is needed.

## Slice 3B · Gameplay and collection

The Hub owns the portrait orientation, SD decoder and tiles. Its child screens
borrow the live state by const reference. Button handlers on the foreground
task use the service under the render lock. The Hub flushes changes on return
and offers a retry after a failed write. The existing sleep hook also flushes
the service. No new save fields or reader cache changes are required.

- A single waiting opponent opens directly. Longer queues let the player pick
  a slot. The service consumes that slot only when the battle starts. The
  battle screen reads the service's snapshot, retaining move IDs and XP
  counters across a turn because the last turn clears the snapshot. Each
  accepted turn produces a single screen with the outcome and next choices.
  Back cancels a submenu. Back at the command menu or forced switch pauses
  and saves. Resume offers a separate, confirmed forfeit.
- The map draws the 160 × 144 flash bitmap at 3× into the current framebuffer.
  The solid pin marks the player. Arrows cycle through unlocked destinations.
  Fly to a previous area to camp or select the current area to toggle walking.
  The catch tally counts the ordinary wild pool. After Blue, Fly also reaches
  Cerulean Cave. Resuming the walk from the cave returns to the frontier.
- Party actions include moves and PP, changing the lead, resolving the oldest
  move choice, level evolution and depositing a member. The bag lists owned
  balls, the four supported medicines and evolution items including Link Cable.
  Field and battle medicine share the HP and status rules. The PC displays
  eight entries per page. Confirm withdraws into a vacancy or asks whom to
  swap with a full party. Transfers protect the last conscious fighter.
- The Gyms list shows each team's highest level. Select a row to see the
  location and badge. Challenge leaders in their towns and enter the League
  at Indigo Plateau. Each win selects the next round. After Blue, visit the
  gyms or Plateau again for the stronger teams.

The supplied extended pack adds back sprites for 004 and 006. Running the
optional generator on a copy now enlarges each back to fit a 144-pixel
square at up to 6× before dithering. The supplied study produces 132 × 102
and 140 × 130 BMPs respectively. The decoder also accepts the original
22 × 17 and 28 × 26 BMPs and scales them as it reads. Fighters without
backs use front art. Missing optional files fall back to the original heroes,
built-in fonts and plain double borders. Each image is closed before the next
is opened.

### Slice 3B verification

All 139 selected Debug CTests passed, including 129 Pokémon cases, nine
language-cache and I18n tests, and the language asset publication regression.
Use a Python interpreter with Pillow for the pack tests.

The five PlatformIO environments passed sequentially in the order
`default`, `pokemon-x3`, `simulator`, `pokemon-simulator-X3` and
`pokemon-simulator-X4`. Both stock executables had zero Pokémon symbols
under `nm -C`. All three stock translation files matched the pre-UI baseline
byte for byte. All seven generated Pokémon headers matched the host build
in each product environment.

The X3 and X4 simulator checks used temporary saves encoded by the production
codec. They covered both queues, Struggle, a forced switch, field and battle
medicine, catching with a full party, pause across restart, forfeit, defeat,
a level-up, a gym, a rematch and Blue's final turn. They also covered map
travel and camp, returning from the cave, learning, both evolution paths,
lead changes, PC pagination, withdrawal and swaps. The layout fixtures set
the party, moves, inventory and progression explicitly. The panel captures
use the regenerated backs. The visible region of each full panel matched
the SDL screenshot, which omits two bezel pixels on each edge. Both the
older extended pack and the original 614 BMPs were also exercised.

Measured on Linux with pioarduino 6.1.19 and SDK `f588436f25c2`. All values
are bytes. OTA headroom subtracts the complete image from 6,553,600.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `default` | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| `pokemon-x3` | 6,295,505 | 77,396 | 6,310,224 | 243,376 |

Stock flash and RAM changed by zero bytes. The product uses 109,522 more
linked flash bytes and 576 more static RAM bytes than stock. The increases
from Slice 3A are 52,336 and 280 bytes.

C3 debug information gives 140 bytes each for Map and Gyms, 144 for Box,
164 for Bag, 168 for Party and 388 for Battle. These are fallible activity
allocations that must outlive a foreground button event and subsequent
render callbacks. The deepest gameplay path holds the 1,648-byte Hub,
Gyms and Battle together for 2,176 bytes. This excludes the service,
allocator overhead, Home, task stacks and transient SD buffers. The largest
individual stack adjustment among the new screens was 208 bytes in the
arena draw. The opening flow still peaks at 224 bytes per frame. Nested calls and the SD driver require
additional stack space.

On a physical X3 or X4, use a backed-up test card. From Home open Pokémon,
enter a queued battle, spend PP, switch and press Back. Sleep and restart.
Resume and check the same HP, PP and opponent. Try a catch with a full
party and withdraw or swap the catch at the PC. Verify a level evolution,
an item evolution, a move replacement, a gym win, the next League round and
a rematch. Fly, camp, resume walking and verify the position after a restart.
Repeat with the 614-BMP pack. Check logs for SD errors and measure free heap,
the largest block and both task stack margins during battle and save.
No EPUB cache reset is needed.

## Slice 4 · Yellow pack and sleep card

### Building and installing the pack

Work offline with Pillow and a copy of the original 614-image pack. Use the
study files listed in Slice 3A. Pass the folder containing both Yellow
sprite directories. The output folder is the one to copy to the SD root.

```sh
python3 scripts/generate_pokemon_ui_art.py --source "$LOCAL_STUDY" \
  --yellow-dir "$YELLOW/gfx/pokemon" --output "$SD_COPY/pokemon"
```

The generator reads IDs from `scripts/data/pokemon-kanto-v2.csv`. Yellow mode
uses `front/<slug>.png` and `back/<slug>b.png` in place of the study sprites.
It keeps the period in `mr.mime`, maps the Nidoran symbols to `f` and `m`,
and drops the apostrophe in `farfetchd`. The two fossil images have no
species ID and are skipped. Missing species files fail generation.

| Files under `/pokemon/` | Count | Purpose |
| --- | ---: | --- |
| `sprites/`, `pokedex/`, `heroes/`, `items/*-stone.bmp` | 614 | Unchanged miniatures, cards, heroes and evolution stones |
| `ui/NNN-{3,4,5}.bmp` | 453 | Three front sizes for each of 151 species |
| `backs/NNN.bmp` | 151 | Back views fitted to the 144-pixel arena at up to 6× |
| `ui/{oak,pokeball,table,table-small,font,frame}.bmp` | 6 | Opening scenes, lettering and borders |
| `items/poke-ball.bmp` | 1 | Inventory icon |
| `manifest.json` | 1 | Original 614 image hashes and dimensions |

The generator trims white margins, enlarges by an integer factor, then
applies a 2 × 2 Bayer pattern. This keeps each dot one screen pixel wide.
The renderer tries smaller front sizes down to 3× before the original
hero. For example, Pidgey's 140 × 140 front exceeds its 132-pixel battle
box, so the arena uses the 105 × 105 variant. Scanlines share the existing
decoder. All icon, card and sprite files stay on SD.

Extract `pokemon-sd-pack-v1.zip` at the card root so that `/pokemon/ui/font.bmp`
exists. The ZIP contains 1,226 files totaling 11,744,101 bytes uncompressed.
All 1,225 BMPs passed header, palette depth, dimension and pixel decoding
checks. All 614 original hashes matched. The ZIP passed CRC and file-by-file
comparison with the unpacked folder.

### Sleep and rematches

In the Hub, press Previous from the first row to reach **SLEEP CARD**.
Confirm toggles it immediately. Only that action writes the preference.
The single byte at `/.crosspoint/pokemon-sleep` is 1 for on and 0 for off.
Absent, unreadable or malformed data defaults to off. The flag is separate
from both `PKSV` v1 slots and `CrossPointSettings`.

Normal sleep uses the card only with an active starter and an enabled flag.
Quick Resume keeps the retained page. The existing sleep hook flushes the
reader first. Under the render lock the card borrows the active state and
uses the existing monochrome sleep refresh. Its temporary UI holds the
decoder, scanlines and SD tiles off the task stack. The Hub may already
have exited. If allocation fails, the configured sleep screen still runs.
The card displays the lead's nickname or species, level, area, up to eight
badges and the number of caught species.

After beating Blue, the League rows show **PLATEAU** away from Indigo.
At the Plateau, the usual round and challenge rules apply.

### Release checks

Measured on Linux with pioarduino 6.1.19 and SDK `f588436f25c2`. Values
are bytes. OTA headroom subtracts the padded image from 6,553,600.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `default` | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| `pokemon-x3` (X3 and X4) | 6,297,415 | 77,396 | 6,312,144 | 241,456 |

Stock flash and static RAM both changed by zero bytes. The product adds
111,432 bytes of linked flash and 576 bytes of static RAM over stock.
The increase since Slice 3B is 1,910 bytes of flash and no static RAM.
C3 debug information still reports a 1,648-byte Hub. Sleep allocates
a 1,504-byte UI only for the duration of drawing the card. The card
drawing function reserves 176 bytes on the C3 stack, excluding callees.

All five profiles built sequentially in the order `default`, `pokemon-x3`,
`simulator`, `pokemon-simulator-X3`, `pokemon-simulator-X4`. Both stock
executables had zero Pokémon symbols under `nm -C`. The three generated
stock translation files matched the baseline at `891e0f1d2` byte for
byte. The seven generated data headers in each product environment matched
the native build.

All 141 selected Debug CTests passed, including 131 Pokémon cases, nine
I18n and language-cache tests and the language asset publication check.
The final run used a private RAM-backed temporary directory for test
fixtures, including the simulated flash image. The language integration
test installs each starter translation through the production flash HAL.

Run the same smoke scenarios on the two reader profiles after building.

```sh
for env in simulator pokemon-simulator-X3; do
  python3 scripts/run_simulator_smoke_test.py --env "$env" --no-build
  python3 scripts/run_simulator_smoke_test.py --env "$env" --no-build --status-bar-feature
  python3 scripts/run_simulator_smoke_test.py --env "$env" --no-build --sleep-screen-colors
done
```

Both passed the EPUB flow, TXT offset and reopen checks, XTC bitmap
visibility checks and sleep color and fallback checks. With the complete
pack, nine panel captures covered the import, lab, two battles, rematches
and sleep card. The Hub also fit both waiting queues on both panels.
On X3, a fresh launch with the flag set reproduced the same sleep card.
Disabling it or omitting the starter reproduced the stock sleep pixels.
Pre-Champion and on-site League checks retained the existing fight rules.

### Physical X3 and X4 checklist

Repeat on each device with a backed-up test card. These checks require
hardware. No EPUB cache reset is needed.

1. Verify both SHA-256 entries. Install the universal X3/X4 image and extract
   the ZIP at the SD root. Check that Home opens Pokémon and that Back
   restores the reader's orientation and button mapping.
2. Preview the legacy Squirtle save and confirm its hashes stay unchanged
   after import. With a separate test save, pick Charmander in Oak's Lab.
   Check the silhouettes, one-pixel shading and battle back view on the panel.
3. Toggle the card on, sleep manually, wake and restart. Confirm the lead,
   area, badge and caught counts. Switch leads, sleep again, then toggle off
   and verify the configured sleep screen returns. Check Quick Resume and
   Night Mode separately. Repeat with a pre-starter save and an invalid flag.
4. Turn pages in EPUB, TXT and XTC, sleep and reopen each book. Verify the
   same position and that reading credit is applied once. Pause a battle
   and confirm HP and PP survive sleep. After Blue, check all five PLATEAU
   rows away from Indigo, then Fly there and start the rematch.
5. Power off before swapping cards. Repeat with only the legacy pack and
   with missing art. Check recovery after restoring the card. Inspect serial
   logs for I/O errors or restarts and measure free heap, largest free block
   and main and render task stack margins during sleep, saving and battle.

## Player readiness

### Rules

- `trailItems` keeps the hourly ball (3/5) and medicine (2/5) rolls and the
  stone pity counter. `battleProgress` selects the tier at 0, 3, 6 and 8 wins.
  Tiers with a choice draw one extra percentile. The first tier draws nothing
  extra, so early saves keep their random sequence.
- `PokemonBattleSession::finish` pays supplies for each League-kind win,
  rematches included. Road and wild wins pay nothing. `addToBag` stops at
  99 and leaves a larger imported count alone.
- `releaseFromBox` is refused during a saved battle. It closes the gap in the
  PC and leaves `seen` and `caught` unchanged. A full party and PC would
  otherwise block every later catch. `PKSV` v1 is unchanged.

### Screens

- The PC list opens a Pokémon's details, then Withdraw or Swap, and Release.
  Release asks again and starts on NO.
- `PokemonScreen::profile` draws the portrait, names, number, level and types
  for Party and PC. Summary adds HP, status, stats and XP. Stats come from
  `battleWorkingStat` with the record's IVs. They leave out badge boosts and
  battle stages.
- `PokemonPokedexActivity` replaces the Hub's card cycler. The index reads no
  artwork, so each step redraws text. It holds 12 species per page. The front
  buttons step by one and the side buttons jump a page through
  `PokemonScreen::pageStep`. Numbers use `No.001` because the pack's font has
  no `#` glyph.
- Battle medicine opens the party on the active fighter. The catch result
  compares the party size before and after the throw. `NEXT: <species>` uses
  a free summary line and yields to a level-up or the hit's effect.

### Player readiness verification

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `4eefdc6c27` default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Player readiness default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Player readiness pokemon-x3 | 6,302,415 | 77,428 | 6,317,136 | 236,464 |

The product build grew by 5,000 bytes of flash and 32 bytes of static RAM
over Slice 4. Twenty-four of those bytes are the larger translation table.
The largest changed screen frames are 208 bytes (`PokemonBoxActivity::paint`,
`PokemonBattleActivity::arena` and `PokemonHubActivity::journey`). The Pokédex
uses 160. These are single-function frames from the C3 disassembly, not
whole-task high-water marks.

Both stock executables had zero Pokémon symbols under `nm -C`. Their three
generated translation files matched `4eefdc6c27` byte for byte with
`--strip-unused`, the option PlatformIO uses.

The full native suite ran 2,947 tests. All 138 Pokémon tests passed. The other
results matched `f49cb88d0`: 19 upstream tests failed or were not built on
this GCC 16 host, and 11 were skipped. The smoke commands from Slice 4 passed
on `simulator` and `pokemon-simulator-X3` with all three option sets.

Static analysis reported no medium or high defects:

```sh
pio check -e pokemon-x3 --fail-on-defect medium --fail-on-defect high
```

On Arch Linux the packaged cppcheck needs `libpcre.so.3`. Put a symlink to
`/usr/lib/libpcre.so.1` with that name in a temporary directory and set
`LD_LIBRARY_PATH` for the command.

Scripted X3 and X4 simulator runs covered each new screen, including 32-byte
nicknames, level 100, empty HP, a full party and supply counts in the hundreds.

### Player readiness hardware checks

Add these to the [physical checklist](#physical-x3-and-x4-checklist). Use a
copy of a save. No cache reset is needed.

1. Fill the party, catch a Pokémon and check that the result says it went to
   the PC. Release it, restart and confirm it's gone but still marked in the
   Pokédex.
2. Step and page through the Pokédex. Check for ghosting, then open a card,
   cycle and go Back to the same species.
3. In a trainer battle, heal a benched Pokémon and confirm its HP after a
   pause and restart. Knock out the first foe and check the `NEXT:` line.
4. Beat a Gym Leader and compare the bag before and after.

## v1.0 hardening (Part 1)

- **Oversized future saves (`PokemonStore`)**: `readFile()` returns an explicit `ReadStatus` (`Absent`, `Ok`, `Oversized`, `Error`). Oversized files peek their 6-byte magic+version header. During `load()`, an oversized slot is skipped so a valid v1 sibling can still load, while two oversized protected slots refuse to load as a blank game. During `save()`, any oversized future-version or unprovable non-`PKSV` file blocks overwrite.
- **Legacy v0.1 diagnostics (`PokemonLegacyImport`, `PokemonStore`, `PokemonService`, `PokemonOpening`)**: `inspectLegacySave()` returns `LegacySaveStatus` (`Absent`, `Ready`, `OlderSnapshotOnly`, `Incompatible`, `ReadError`). I/O and allocation failures never disguise as `Absent`. When a newer valid v0.1 snapshot exceeds v1 limits (>151 box or >255 stones), the opening offers `OlderSnapshotOnly` with a notice or shows `Incompatible` before allowing `NEW GAME`. `importLegacySave(expectedSequence)` binds the import to the previewed snapshot sequence.
- **Sleep and restart checkpoints (`PokemonHooks`, `ActivityManager`, readers)**: `onReaderFlush()` and `onBeforeSleep()` return `bool`, and `flushIfDirty()` retries a dirty save in `ActivityManager::goToSleep()` after `exitActivity()` and stack teardown free reader heap without double-crediting reading time. Restart checkpoints log flush failures without blocking book progress saves.
- **Stock OTA protection & release packager (`OtaUpdater`, `OtaUpdateActivity`, `scripts/package_pokemon_v2_release.py`)**: Under `CROSSINK_ENABLE_POKEMON`, stock CrossInk OTA checks and installs are disabled and report `STR_POKEMON_OTA_DISABLED` without prompting for Wi-Fi. `scripts/package_pokemon_v2_release.py` now validates and packages all 1,225 Yellow SD-pack BMPs alongside `firmware-x3-x4.bin` while keeping `manifest.json` pinned to the 614 base assets.
- **Core gameplay and engine safety**:
  - `PokemonBattleActivity` warns (`PC BOX FULL!` / `CANNOT CATCH`) before consuming a wild encounter when party and PC Box are both full, keeping the encounter queued on `BACK` or allowing `FIGHT ONLY` for XP.
  - `evolvePokemon()` calls `ensureDamagingMoveOnEvolution()` after `learnAtLevel()` so evolving without a damaging move places the highest-level damaging move with `level <= p.level` into an empty slot or `pendingMoves` without overwriting chosen moves.
  - `PokemonBattle.cpp` shares `canHitOhko()` between OHKO execution and `estimateMoveDamage()`, so underleveled OHKO moves estimate `0`.
  - `PokemonKantoMap.cpp` keeps `MAP_UNCAUGHT_WEIGHT_MULTIPLIER` (3×) active while any reachable evolution in a species' family remains uncaught.
  - `PokemonSaveCodec.cpp` rejects `gauntletRound != 0` when `map.area != MAP_INDIGO_PLATEAU`. `startNewGame()` and `applyCreditedMinutes()` cap `bankedMinutes` / credited deltas at `MAX_BANKED_MINUTES` (`1,000,000`).

## Walkthrough redesign & gameplay overhaul

- **Wild & supply cadence (`PokemonGame`)**: `ENCOUNTER_CHECK_MINUTES = 10` (50% roll, guaranteed on 3rd check / 30 min). `SUPPLY_CHECK_MINUTES = 30` (50% badge-scaled Ball, 40% badge-scaled Medicine including `BagItem::Revive = 15` and `BagItem::FullHeal = 23`; evolution stone pity stays on the 60-min mark). Both `Revive` and `FullHeal` work in `ITEM` and in battle via `applyMedicine()`, and `Inventory::ids` holds 15 slots.
- **Fixed Red/Blue route trainers (`scripts/data/pokemon-trainers.csv`, `PokemonTrainers`)**: 42 classic trainers across all 14 main-path routes generated by `scripts/generate_pokemon_trainers.py` via `pokemon-tables.extra_scripts`. `PokemonState::defeatedTrainers` (`uint64_t`) tracks defeated bits; skipping leaves the bit unset for later revisits. Winning pays a badge-scaled `+1` supply reward via `lastRewards_`. Cleared routes post-Champion and Cerulean Cave fall back to repeatable Lv55–75 Ace/Cooltrainer rematches (`trainerId = 0xFF`).
- **`PKSV` v2 & 3 save slots (`PokemonSaveCodec`, `PokemonStore`, `PokemonService`)**: `PKSV` v2 serializes `defeatedTrainers` and `RoadTrainer`/`SavedBattle` `trainerId`, decodes legacy `PKSV` v1 saves seamlessly, and protects future versions (`> 2`). Three independent slots live at `pokemon-save{,2,3}-{a,b}.bin` with active slot stored in `/.crosspoint/pokemon-slot`. `PokemonService::switchSlot()` flushes dirty state, aborts during an open battle, and keeps only one `PokemonState` in RAM.
- **UI & SD pack (`generate_pokemon_ui_art.py`, `package_pokemon_v2_release.py`, `src/activities/pokemon/`)**: Added `/pokemon/ui/badges.bmp` (192×24, 8 crisp 24×24 1-bit Kanto badges, 1,226 BMPs total in the pack) with geometric fallback. Hub adapts to Town vs Route with plain-English reading status and an in-town Gym/League confirmation card; `PokemonTrainerCardActivity` replaces `PokemonGymsActivity` with a spoiler-free 2×4 badge grid; `PokemonMapActivity` focuses solely on Fly/inspect with black-cased white visited road ribbons and corner-bracket reticles; `PokemonOptionsActivity` houses Sleep Card, 3-slot switcher, and on-route PC Box shortcut.
- **Measurements**:
  - `default`: 6,185,983 B linked flash (+0 B vs `4eefdc6c27`), 76,820 B static RAM (+0 B), 6,200,704 B image, 352,896 B OTA left, 0 Pokémon symbols (`nm -C`).
  - `pokemon-x3`: 6,314,149 B linked flash, 77,540 B static RAM, 6,328,880 B image, 224,720 B OTA left.
  - Largest C3 stack frames (disassembly): `PokemonHubActivity::journey` 256 B, `PokemonTrainerCardActivity::paint` 224 B, `PokemonHubActivity::renderGymConfirm` 208 B, `PokemonHubActivity::menu` 192 B, `PokemonMapActivity::paint` 144 B, `PokemonOptionsActivity::paint` 128 B, `PokemonStore::peekSlot` 112 B, `PokemonService::switchSlot` 80 B, `PokemonGbUi::textTight` 64 B.


### Hardening Part 1 verification

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `4eefdc6c27` default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Hardening Part 1 default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Hardening Part 1 pokemon-x3 | 6,297,271 | 77,436 | 6,312,000 | 241,600 |

Disabling stock OTA on `pokemon-x3` reduced the firmware image by 5,136 bytes (from 6,317,136 B to 6,312,000 B), raising OTA headroom to 241,600 B while static RAM increased by 8 bytes (77,428 B → 77,436 B). Both `default/firmware.elf` and `simulator/program` had zero Pokémon symbols under `nm -C`, and stock generated `I18nKeys.h`, `I18nStrings.h`, and `I18nStrings.cpp` matched `4eefdc6c27` byte for byte with `include_pokemon=False` and `--strip-unused`.

All 156 selected C++ CTests passed (147 Pokémon tests + 9 I18n/Language tests), plus all 15 Python `pokemon_art_pack` tests passed under `/usr/bin/python3` (with Pillow). `scripts/package_pokemon_v2_release.py` validated the 1,225-BMP Yellow SD pack (614 base manifest entries).

## v1.0 hardening (Part 2 — B1–B3)

- **B1 — Transient reading recap (`PokemonService`, `PokemonHubActivity`)**: Volatile (non-persisted, zero `PKSV` v1 change) `recentMinutes_` and `recentXp_` counters track active reading minutes and per-member passive XP delta (`after / READING_MINUTES_PER_XP - before / READING_MINUTES_PER_XP`) whenever `credit()` runs with `starterSpeciesId != 0`. The Hub displays `READ <M>M · +<XP> XP` (or `READ <H>H <M>M · +<XP> XP`) and calls `clearReadingRecap()` in `onExit()` so sub-screen visits keep the recap visible.
- **B2 — Queue eviction protection, caught marks & skip (`PokemonGame`, `PokemonBattleActivity`, `PokemonScreen`)**: When `s.wildCount == WILD_CAPACITY`, `findWild()` protects `Acquisition::Legendary` species from eviction by non-legendaries and picks victims in order: (1) caught non-legendary, (2) duplicate non-legendary, (3) any non-legendary only if incoming is Legendary. `PokemonScreen::caughtMark()` is shared between the Pokédex and wild queue. Selecting any queued wild or road trainer opens `View::Encounter` (`FIGHT` / `SKIP`, preserving `View::BoxFull` protection before consuming a wild encounter).
- **B3 — Ergonomics (`PokemonGame`, `PokemonBattleSession`, `PokemonService`, `PokemonMapActivity`, `PokemonBoxActivity`, `PokemonPartyActivity`, `PokemonBattleActivity`, `PokemonGymsActivity`)**:
  - `partyNeedsRest()` / `restInTown()` heal the party in towns when not battling or in the League gauntlet. Map offers `REST · HEAL PARTY` with a `PARTY RESTED!` notice and shows `RESETS ROUTE STEPS` when flying from an active route (`state.map.steps > 0`).
  - `PokemonService::pendingEventCount()` returns at least `1` while a battle is paused (`savedBattle.kind != BattleKind::None`).
  - `PokemonBattleSession` tracks transient `std::array<BattleReward, 3> lastRewards_` (actual items added after the 99 cap, cleared on every `begin()`/`finish()`), exposed via `PokemonService::lastRewards()` and rendered in the League victory dialogue alongside XP/level lines.
  - PC Box (`View::List`) jumps 8 slots per side-button press (`pageStep()` + clamp-before-wrap matching `PokemonPokedexActivity`).
  - Party `View::Learn` displays the incoming move's type, power, and accuracy (using `--` for 0 power/accuracy).
  - Battle remembers the last selected legal move slot per party member (`uint8_t lastMove[PARTY_SIZE]{}`).
  - Gyms displays `5 IN A ROW · NO FLYING` when selecting Lorelei with `gauntletRound == 0`.

### Hardening Part 2 verification

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `4eefdc6c27` default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Hardening Part 2 default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Hardening Part 2 pokemon-x3 | 6,300,145 | 77,468 | 6,314,864 | 238,736 |

Stock `default` stayed strictly `+0 B` flash and `+0 B` static RAM vs `4eefdc6c27`, with zero Pokémon symbols under `nm -C` in both `default/firmware.elf` and `simulator/program`, and byte-identical stock generated `I18nKeys.h`, `I18nStrings.h`, and `I18nStrings.cpp` (`include_pokemon=False`, `--strip-unused`). `pokemon-x3` grew by 2,874 B of linked flash, 32 B of static RAM, and 2,864 B of image size vs Part 1 (`6,312,000 B` → `6,314,864 B`, leaving `238,736 B` in the OTA slot).

Largest single-function C3 stack frames in touched screens (`pokemon-x3/firmware.elf`): `PokemonHubActivity::journey()` `224 B`, `PokemonBoxActivity::paint()` `208 B`, `PokemonBattleActivity::arena()` `208 B`, `PokemonScreen::partyList()` `160 B`, `PokemonBattleActivity::picker()` `160 B`, `PokemonPartyActivity::details()` `144 B`, `PokemonMapActivity::paint()` `144 B`, `PokemonGymsActivity::paint()` `144 B`, `PokemonBattleActivity::act()` `144 B`, `PokemonBattleActivity::result()` `128 B`, `PokemonBattleActivity::commands()` `128 B`.

All 161 selected C++ CTests passed (152 Pokémon tests + 9 I18n/Language tests), all 15 Python `pokemon_art_pack` tests passed under `/usr/bin/python3`, and all 6 simulator smoke runs passed (`simulator` and `pokemon-simulator-X3` across default, `--status-bar-feature`, and `--sleep-screen-colors`). Live X3 and X4 simulator screenshots verified Hub reading recap, Party move-learn info, Town Rest, Map reset-steps warning, League 5-in-a-row warning, Gym victory rewards, Queue caught mark, and Encounter Fight/Skip with zero overlap or clipping. Released `firmware-x3-x4.bin` (`SHA-256 52bff0cff4e28f544f20531d45b7acfa73e00ea8b561aca92be2224ac6df9706`) and verified `SHA256SUMS.txt`.

## v1.0 Release Summary

Final v1.0 release measurements and architecture updates superseding earlier slice notes above:

- **25-hour Kanto journey (`1,500 min`):** Halved route step counts from 50h to 25h, capped Gym banking at 50% of the following route, and drained passed undefeated route trainer milestones whenever queue slots free up.
- **Economy & progression:** Reading awards `3 XP / 2 min` (`1.5 XP/min`), battle XP factor is `85`, trail supplies roll every 20 minutes, Evolution Stones / Link Cables roll every 30 minutes (20% chance, guaranteed by 5th check = 2.5h), book open starts a 2-minute active window, pre-starter reading does not bank, and reading recap persists across sleep via `/.crosspoint/pokemon-recap`.
- **Save format (`PKSV` v3) & 240-slot PC Box:** `BOX_SIZE = 240` (12 Gen 1 boxes × 20), `sizeof(PokemonState) = 15,176 B`, transient save scratch `MAX_SAVE_BYTES = 16,384 B` (full 240-box + 6-party + paused-battle save encodes to `14,637 B`). `PKSV` v3 keeps the v2 wire layout and automatically migrates `PKSV` v1/v2 saves by scaling `steps` and `bankedSteps` to the 25-hour map and 50% bank cap.
- **Reusable TM Case & Yellow content:** All 55 Pokémon Yellow TMs/HMs (`TM01`–`TM50`, `HM01`–`HM05`) stored as `151 × uint64_t` flash bitmasks (`1,208 B` flash, `0 B` RAM, `0 B` save), unlocked progressively across Badges 1–8. Added 44 fixed route trainers (including Pokémon Tower Rockets), Silph Co. Giovanni + Master Ball gating Saffron Gym, exact Yellow Lv10 starter gifts, one-of-a-kind legendaries (no duplicate wild queueing), permanent Rename & Relearn Move, and Hall of Fame / 151/151 Diploma screens.
- **SD Art Pack:** `scripts/package_pokemon_v2_release.py` validates and packages all **1,269** 1-bit BMPs (614 base + 453 Yellow 3×/4×/5× fronts + 151 backs + 8 UI/badge sheets + 11 Bag item icons + 32 trainer portraits) plus `POKEMON_ASSET_LICENSES.md`.
- **ESP32-C3 stack & stock isolation:** Placement-new `clearSavedBattle()` keeps every Pokémon function at `≤ 256 B` stack frame on C3. Stock `default` firmware stays `+0 B` flash / `+0 B` static RAM with `0` Pokémon symbols.
