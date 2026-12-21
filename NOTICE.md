# Licenses and Third-Party Notices

This repository combines original Pokémon companion firmware additions by
`padge01`, upstream CrossInk / CrossPoint Reader firmware, Gen 1 battle engine
and data tables derived from `thebitsworld/xteink-pokemon-game`, and
third-party libraries.

## 1. Original Pokémon Companion Additions — MITNC-1.0

- **Copyright:** Copyright (c) 2026 padge01
- **License:** MIT + NO CLAUDE License (`MITNC-1.0`, `SPDX-License-Identifier: LicenseRef-MITNC-1.0`) — see [LICENSE](LICENSE)
- **Scope:** Original reading-driven Kanto walking map, progression rules,
  save service & `PKSV` codec, legacy v0.1 importer, reusable TM Case, fixed
  trainer milestones, Game Boy UI & screens (`src/pokemon/`,
  `src/components/pokemon/`, `src/activities/pokemon/`,
  `lib/Pokemon/Pokemon{Game,KantoMap,LegacyImport,SaveBytes,SaveCodec,Species,State,Tms,Tracker}.*`,
  `scripts/generate_pokemon_{map,tms,trainers,ui_art,icon_art,pokedex_art,v2_species}*`,
  `scripts/package_pokemon_v2_release.py`, `docs/pokemon/`, and corresponding
  host tests).

## 2. Derived Gen 1 Battle Engine & Battle Data — MIT

- **Upstream source:** `thebitsworld/xteink-pokemon-game` v2.1.0 (commit `ace5fe078`, authored by Vu Truong; distributed under the MIT License — see [LICENSE-CROSSPOINT](LICENSE-CROSSPOINT))
- **Scope:** Core turn-based Gen 1 battle engine, type chart, and battle data
  tables/generators (`lib/Pokemon/PokemonBattle.{h,cpp}`,
  `lib/Pokemon/PokemonBattleTypes.h`, `lib/Pokemon/PokemonTypeChart.{h,cpp}`,
  `lib/Pokemon/Pokemon{BaseStats,GymData,ItemData,Learnsets,MoveData}.cpp`,
  `scripts/data/pokemon-{stats,moves,learnsets,items,gyms}.csv`,
  `scripts/generate_pokemon_{stats,moves,learnsets,items,gyms}*.py`, and
  `test/pokemon_battle/`, `test/pokemon_type_chart/`).

## 3. Upstream CrossPoint Reader / CrossInk Firmware — MIT

- **Copyright:** Copyright (c) 2025 Dave Allie; Copyright (c) 2025 CrossPoint Reader organization
- **License:** MIT License — see [LICENSE-CROSSPOINT](LICENSE-CROSSPOINT)
- **Scope:** Upstream e-reader firmware, EPUB/TXT/XTC engines, reader UI,
  transfer services, and build tooling.

## 4. Third-Party Libraries & Submodules

All third-party libraries and submodules (`freeink-sdk/`, SdFat, ArduinoJson,
PNGdec, JPEGDEC, AnimatedGIF, wolfSSL, QRCode, WebSockets, GoogleTest, and
bundled fonts/hyphenation data) retain their own licenses and copyright notices
as distributed in their respective directories and dependencies.

## 5. Pokémon Data, Optional Artwork Packs & Fan-Project Disclaimer

Gen 1 game parameters (species, stats, learnsets, moves, and TM/HM
compatibility) were cross-checked against public Gen 1 references including
`@pkmn/dex`, `pret/pokeyellow`, and PokeAPI. No copyrighted Nintendo artwork is
embedded in firmware source code. Optional SD-card art packs distributed alongside firmware releases are **not**
covered by either the MIT or MITNC-1.0 code licenses and ship with this
`RIGHTS_AND_ATTRIBUTION.md` notice.

Pokémon and Pokémon character names are trademarks of Nintendo, Creatures Inc.,
and GAME FREAK inc. This project is an independent, non-commercial fan project
and is not affiliated with, endorsed by, or sponsored by Nintendo, Creatures
Inc., GAME FREAK inc., or The Pokémon Company.
