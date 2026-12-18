# Pokémon v1 architecture

Slice 0 adds an SD artwork check to the optional X3 firmware. Home → Pokémon opens four starter portraits. Confirm switches between the grid and Charmander’s Pokédex card. Back returns to Home. There is no game state, migration, reading credit or save file in this slice.

## Where code belongs

1. **Rules and data in `lib/Pokemon/`**. Keep the rules deterministic and host-testable. Pass in elapsed time, input events and randomness explicitly. Keep rendering, SD access, Arduino and CrossInk settings out of this library. Slice 0 defines just the species limit and evolution-item IDs needed by the art paths.
2. **Integration and persistence in `src/pokemon/`**. `PokemonHooks.h` is the only entry point from CrossInk. The future service will own the active session and apply rules. Its store will validate and write version 1 of `PKSV`. A separate, read-only importer will decode v0.1 `PKV2` into the current model. Prefer a valid current save, preserve the original, validate the converted state before committing it and verify the new save by reading it back. Repeating an import must never duplicate progress or overwrite a newer save.
3. **Screens in `src/activities/pokemon/`**. Give each screen a small activity. Use the activity manager for navigation and lifetime, logical buttons for input, and the render lock for display state. Shared SD paths and bitmap drawing live in `src/components/pokemon/`. Screens ask the service to change game state and never interpret save bytes.

## CrossInk boundary

Guard every integration include, action, hook call and product implementation with `#if defined(CROSSINK_ENABLE_POKEMON)`. Leave the flag undefined in stock builds. Only `pokemon-x3`, `pokemon-simulator-X3` and `pokemon-simulator-X4` opt in. The product flag selects the version label. Keep Home integration to the menu and factory callback. Keep themes, sleep artwork, reader cache formats and `CrossPointSettings` independent.

EPUB, TXT and XTC report entry, accepted page turns, polling, exit and flush before a restart that bypasses exit. A borrowed book path expires when the hook returns. The activity manager calls the sleep hook with the render lock held. Polling stays silent. Future hooks must avoid SD writes on every page turn and must tolerate both sleep and exit for the same session.

Stock output must stay byte-for-byte unchanged for identical build inputs. The translation scanner sees references inside inactive preprocessor guards, so stock generation excludes `STR_POKEMON*` from IDs, glyph sets, strings and source hashes. Test the generated files against the stock baseline. Compare the linked sizes and check the stock ELF with `nm -C`. Firmware built from different Git revisions embeds different provenance.

## SD artwork

The two offline generators convert user-supplied art. The packaging tool checks 614 one-bit BMPs and their dimensions. The artwork stays on SD and is never linked into firmware.

| Source under `/pokemon/` | Dimensions | Contents |
| --- | --- | --- |
| `sprites/NNN.bmp`, `heroes/NNN.bmp` | 40 × 30, 120 × 90 | Species 001–151 |
| `pokedex/portrait/NNN.bmp`, `pokedex/landscape/NNN.bmp` | 472 × 708, 288 × 432 | Cards for the current orientation |
| `items/*.bmp`, `heroes/items/*.bmp` | 32 × 32, 64 × 64 | Five evolution stones |

The check opens one handle per distinct file on entry and closes all five on exit. One in-place decoder keeps the palette off the render stack. Drawing uses the renderer’s reusable scanline buffers and the existing framebuffer. A missing or invalid image clears the partial view and shows the translated SD instruction.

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
