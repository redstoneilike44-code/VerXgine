# VerXgine

A dark, minimalist desktop chess GUI for UCI engines, written in C++17 with
Qt 6 Widgets. It was made for **VerXhess**, its author's own engine, and works
with any UCI engine (Stockfish, for example).

<!-- Screenshot: put a picture at docs/screenshot.png and replace this comment with
     ![VerXgine](docs/screenshot.png) -->
*Screenshot to come.*

## What it does

- You vs You, You vs Engine, Engine vs Engine, with clocks or a time per move
- Live engine output, eval bar, raw UCI debug panel, VerXhess's search tree
- Analysis mode: an engine follows the position as you step through a game
- Matches: N games between two engines, openings from an EPD file, score and Elo
- PGN save and load, FEN copy and paste, arrows and square marks, sounds,
  several piece sets and board themes
- **Anarchy mode**: illegal moves are played, not refused, and a king can be captured
- Its own rules module (no chess library), checked with perft
- Colorblind-friendly: every color that means something is bright and high-contrast

The [manual](docs/MANUAL.md) explains everything in detail.

## Build

On Arch Linux:

```sh
sudo pacman -S --needed qt6-base qt6-svg qt6-multimedia cmake gcc
cmake -B build && cmake --build build -j16
./build/verxgine
```

Other systems need the same parts: a C++17 compiler, CMake and Qt 6
(Widgets, Svg, Multimedia).

## Install for your user

```sh
./install.sh            # or: cmake --build build --target install-launcher
```

No root needed. It builds VerXgine if needed and creates three files:

- `~/.local/bin/verxgine`: a command that runs the binary built in this folder,
  so after a rebuild there is nothing to install again
- `~/.local/share/applications/verxgine.desktop`: the entry in the app launcher
  (it can be pinned), made from `resources/verxgine.desktop.in`
- `~/.local/share/icons/hicolor/512x512/apps/verxgine.png`: the icon

`./install.sh --uninstall` removes them again. To copy the program somewhere
instead (for a package, for example): `cmake --install build --prefix <dir>`.

Tests: `cd build && ctest` (the engine tests use VerXhess and Stockfish when
they are installed and skip them otherwise).

## License

VerXgine is free software under the **GNU General Public License, version 3 or
(at your option) any later version** (GPL-3.0-or-later).
Copyright © 2026 redstoneilike44-code. See [LICENSE](LICENSE).

## Credits

**Pieces** (each set's folder holds its license; details in
[resources/pieces/README.md](resources/pieces/README.md)):

| Set | By | License |
|-----|----|---------|
| cburnett | Colin M.L. Burnett | GPL-2.0-or-later |
| chessnut | Alexis Luengas | Apache-2.0 |
| fantasy, spatial, celtic | Maurizio Monge | MIT |
| shapes | flugsio | CC-BY-SA-4.0 |

**Sounds:** move, capture, check, castling and game-end sounds from
[PyChess](https://github.com/pychess/pychess) (GPL-3.0-or-later); source,
original file names and checksums in
[resources/sounds/LICENSE.md](resources/sounds/LICENSE.md).
