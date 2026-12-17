# Pokémon v1 architecture

Slice 0 adds an SD artwork check to the optional X3 firmware. Home → Pokémon opens four starter portraits. Confirm switches between the grid and Charmander’s Pokédex card. Back returns to Home. There is no game state, migration, reading credit or save file in this slice.

## Where code belongs

1. **Rules and data in `lib/Pokemon/`**. Keep the rules deterministic and host-testable. Pass in elapsed time, input events and randomness explicitly. Keep rendering, SD access, Arduino and CrossInk settings out of this library. Slice 0 defines just the species limit and evolution-item IDs needed by the art paths.
2. **Integration and persistence in `src/pokemon/`**. `PokemonHooks.h` is the only entry point from CrossInk. The future service will own the active session and apply rules. Its store will validate and write version 1 of `PKSV`. A separate, read-only importer will decode v0.1 `PKV2` into the current model. Prefer a valid current save, preserve the original, validate the converted state before committing it and verify the new save by reading it back. Repeating an import must never duplicate progress or overwrite a newer save.
3. **Screens in `src/activities/pokemon/`**. Give each screen a small activity. Use the activity manager for navigation and lifetime, logical buttons for input, and the render lock for display state. Shared SD paths and bitmap drawing live in `src/components/pokemon/`. Screens ask the service to change game state and never interpret save bytes.

## CrossInk boundary

Guard every integration include, action, hook call and product implementation with `#if defined(CROSSINK_ENABLE_POKEMON)`. Leave the flag undefined in stock builds. Only `pokemon-x3` and `pokemon-simulator-X3` opt in. The product flag selects the version label. Keep Home integration to the menu and factory callback. Keep themes, sleep artwork, reader cache formats and `CrossPointSettings` independent.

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

## Slice 0 measurements

Measured on Linux with pioarduino 6.1.19 and SDK `f588436f25c2`. All figures are bytes. The OTA check uses the complete image, including padding and headers, against either 6,553,600-byte app slot in `partitions.csv`.

| Build | Linked flash | Static RAM | Firmware image | OTA space left |
| --- | ---: | ---: | ---: | ---: |
| `4eefdc6c27` default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Slice 0 default | 6,185,983 | 76,820 | 6,200,704 | 352,896 |
| Slice 0 pokemon-x3 | 6,190,293 | 76,836 | 6,205,024 | 348,576 |

The product adds 4,310 bytes of linked flash and 16 bytes of static RAM. The activity allocation is 540 bytes on C3, excluding the five HAL file wrappers and renderer scratch space. These are build measurements. Free heap, largest block and task stack margin still need to be measured on hardware.

The stock and base builds produced identical translation files and identical sorted symbol listings from `nm -C -S --size-sort`, with zero Pokémon symbols. The two firmware images differ in build timestamps, revision and merged string references, assertion line numbers and image digests. Their sizes match.

Use `uvx --from "pioarduino==6.1.19" pio run -e <environment>` for each of `default`, `pokemon-x3`, `simulator` and `pokemon-simulator-X3` in that order. Run translation generation and CMake configuration separately from PlatformIO because they can regenerate translation files.

On a physical X3, boot the product build with the SD pack, select Pokémon and check 001, 004, 007 and 025. Toggle twice, exit and reopen. Repeat after powering down and removing the pack. Expect “Copy /pokemon to SD card.” and a working Back button. Read and turn pages in all three formats, then sleep and wake. Check serial logs for storage errors or restarts. No reader cache reset is needed.
