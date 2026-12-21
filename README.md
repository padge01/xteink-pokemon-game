# Xteink Pokémon Game

<a href="https://ko-fi.com/padge01"><img src="https://storage.ko-fi.com/cdn/kofi6.png?v=6" alt="Buy Me a Coffee at Ko-fi" height="36"></a>

![Pokémon for Xteink X3 / X4: Read Books, Explore Kanto, Catch All 151](./docs/pokemon/images/banner.png)

Custom firmware for **Xteink X3 and X4** e-readers (built on [CrossInk 2.1](https://github.com/uxjulia/CrossInk)) that turns your reading into a Gen 1 Pokémon adventure.

It started in v0.1 as a simple reading leveler inspired by [Joshua Miller's CrossPoint Reader Companion](https://github.com/JoshuaMillerCode/crosspoint-reader-companion). **v1.0** grows it into a full Kanto journey: read your EPUB, TXT, or XTC books normally, and your real page turns walk you through Kanto, train your team, and line up wild encounters, trainers, Gyms, and items for whenever you want a break.

- **[Download & Install Page](https://padge01.github.io/xteink-pokemon-game/install.html)**
- **[GitHub Releases](https://github.com/padge01/xteink-pokemon-game/releases)**
- **[Player Guide](./docs/pokemon/README.md)** · **[FAQ](./docs/pokemon/faq.md)** · **[v0.1 Leveler Guide](./docs/pokemon/v0.1-guide.md)**

## Screenshots

![Oak's Lab, Viridian Forest Hub, Kanto Town Map, and Giovanni Battle](./docs/pokemon/images/hero-banner.png)

![Trainer Card, TM Case, Pokédex Card, and Hall of Fame](./docs/pokemon/images/screens-more.png)

## Supported devices

- **Xteink X3 & X4:** Supported via one shared firmware (`firmware-x3-x4.bin`). Physically tested on an X3 so far; X4 verified in the simulator.
- **X4 Classic, X4 Pro, Sticky, Picco:** Not supported yet (different chip / touch hardware). Do not flash this file onto them.

## Install

Use the **[guided install page](https://padge01.github.io/xteink-pokemon-game/install.html)** for step-by-step tabs, or do it manually:

1. Download `xteink-pokemon-x3-x4-full-v1.0.0.zip` from [Releases](https://github.com/padge01/xteink-pokemon-game/releases) and extract it on a computer. Do not copy the ZIP itself to the SD card.
2. Back up your SD card (especially `/.crosspoint/`), then merge the extracted `pokemon/` folder onto the SD-card root. **Do not format the card or delete existing folders.**
3. Flash `firmware-x3-x4.bin`:
   - **Already on CrossInk (X3 or X4):** Copy `firmware-x3-x4.bin` to the SD-card root and run **Settings → System → SD Card Firmware Update**.
   - **Stock X3 (SD card only):** Install CrossInk once with [Inky Flash Tools](https://inky.crossink.dev/#flash-tools) (tick **I have a locked device** for SD `update.bin`), then run the SD Card Firmware Update above.
   - **Stock X4 (USB-C):** Flash `firmware-x3-x4.bin` in Chrome or Edge using [xteink.dve.al](https://xteink.dve.al/) or [Inky](https://inky.crossink.dev/#flash-tools), then press **Reset** and hold **Power** for 3 seconds.
4. Open **Pokémon** from Home. Existing v0.1 saves can be imported safely without touching the originals.

Future updates only need `firmware-x3-x4.bin` uploaded over Wi-Fi File Transfer.

## Looking for the original v0.1 leveler?

If you prefer the original reading-only Pokémon leveler without battles or the Kanto map, two editions are available alongside v1.0:

- **[v0.2.0 Lite](https://github.com/padge01/xteink-pokemon-game/releases/tag/v0.2.0)** ([installer](https://padge01.github.io/xteink-pokemon-game/install.html?release=v0.2.0)): original reading leveler on CrossInk 2.1 for X3 & X4
- **[v0.1.2 Legacy](https://github.com/padge01/xteink-pokemon-game/releases/tag/v0.1.2)** ([installer](https://padge01.github.io/xteink-pokemon-game/install.html?release=v0.1.2)): original reading leveler on CrossInk 1.5 for X3 only

See the [v0.1 Leveler Guide](./docs/pokemon/v0.1-guide.md) for details.

## Docs & Source

- [Player Guide](./docs/pokemon/README.md): how playing, reading, towns, Gyms, and saves work
- [FAQ & Troubleshooting](./docs/pokemon/faq.md)
- [v0.1 Leveler Guide](./docs/pokemon/v0.1-guide.md)
- [Architecture](./docs/pokemon/architecture.md) · [Save-file Formats](./docs/file-formats.md) · [Changelog](./CHANGELOG.md)

Build from source with PlatformIO:

```sh
git submodule update --init --recursive
pio run -e pokemon-x3
```

## Support

Xteink Pokémon Game is free and open source. If it has made reading more fun and you would like to support continued development and testing, you can leave an optional tip on [Ko-fi](https://ko-fi.com/padge01).

## Credits & License

- [CrossInk](https://github.com/uxjulia/CrossInk) and [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)
- [thebitsworld/xteink-pokemon-game](https://github.com/thebitsworld/xteink-pokemon-game) (v2.1.0, Vu Truong)
- [Joshua Miller's CrossPoint Reader Companion](https://github.com/JoshuaMillerCode/crosspoint-reader-companion)
- [PokeAPI Sprites](https://github.com/PokeAPI/sprites) and [u/xDaftTurtle](https://www.reddit.com/r/XTEINK/comments/1ve0pr4/comment/p1lpy0w/?context=3) (Pokédex cards via [Tesserae](https://github.com/dmellok/tesserae))

Original Pokémon code by `padge01` is under `MITNC-1.0` ([LICENSE](./LICENSE)). CrossInk, CrossPoint Reader, and `thebitsworld` code remain under MIT ([LICENSE-CROSSPOINT](./LICENSE-CROSSPOINT)). Full attribution is in [NOTICE.md](./NOTICE.md).

Pokémon and related names, characters, and artwork belong to their respective rights holders. This is an unofficial fan project and is not affiliated with or endorsed by Nintendo, Creatures Inc., GAME FREAK Inc., The Pokémon Company, Xteink, CrossInk, or CrossPoint Reader. Optional tips support development and testing; they do not purchase access to Pokémon content.
