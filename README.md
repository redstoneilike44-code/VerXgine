# VerXgine

A dark, minimalist desktop chess GUI for UCI engines, written in C++17 with Qt 6 Widgets.

- You vs You, You vs Engine, Engine vs Engine
- Live engine output, eval bar, big clocks, raw UCI debug panel
- Engine manager with generated UCI option forms
- **Anarchy mode**: illegal moves are played, not refused, and a king can be captured
- Own rules module (no external chess library), verified with perft
- Colorblind-friendly: every meaningful color is bright and high-contrast

## Build (Arch Linux)

```sh
sudo pacman -S --needed qt6-base qt6-svg cmake gcc
cmake -B build && cmake --build build -j16
./build/verxgine
```

## Tests

```sh
./build/verxgine_tests                 # perft, SAN, FEN, game-end rules, PGN
./build/verxgine_tests divide 3 "<fen>" # per-move perft counts, for debugging
./build/verxgine_guitest -platform offscreen  # clicks and drags on the real board
cd build && ctest                        # both
```

## Controls

- Click a piece, then a target square, or drag it. Cyan dots show the legal moves.
- Promotion: a picker opens on the promotion square; click outside it to cancel.
- Left/Right, Home/End or a click in the move list browse the game. While browsing,
  the board is read-only (press End to get back to the game).
- Ctrl+F flips the board, Ctrl+D toggles the engine debug panel, Ctrl+N starts a new game.

## Roadmap

1. Window, logo, dark theme, board with start position ✔
2. Rules module + perft tests ✔
3. You vs You with click and drag moves ✔
4. UCI engines, You vs Engine
5. Engine vs Engine, clocks, eval bar, engine output, debug panel
6. Engine manager with options
7. Anarchy mode
8. PGN save/load, FEN copy/paste, polish

## Layout

| Path | Contents |
|------|----------|
| `src/chess/` | Rules module (board, FEN, move generation, SAN, PGN). No Qt. |
| `src/game/` | Game controller: turns, modes, browsing |
| `src/ui/` | Board widget, move list, main window, theme, dialogs |
| `resources/pieces/` | Piece SVGs (cburnett set, see its `LICENSE`) |
| `tests/` | Rules tests (`verxgine_tests`), GUI tests (`verxgine_guitest`) |

## License

GPL-3.0-or-later. Copyright © 2026 redstoneilike44-code. See `LICENSE`.
Piece images by Colin M.L. Burnett, GPL-2.0-or-later; see `resources/pieces/LICENSE`.
