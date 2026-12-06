# VerXgine manual

Everything VerXgine can do, and how. For a short overview, see the
[README](../README.md).

- You vs You, You vs Engine, Engine vs Engine
- Live engine output, eval bar, big clocks, raw UCI debug panel
- Engine manager with generated UCI option forms
- **Anarchy mode**: illegal moves are played, not refused, and a king can be captured
- Own rules module (no external chess library), verified with perft
- Colorblind-friendly: every meaningful color is bright and high-contrast

## Build (Arch Linux)

```sh
sudo pacman -S --needed qt6-base qt6-svg qt6-multimedia cmake gcc
cmake -B build && cmake --build build -j16
./build/verxgine
```

To put VerXgine in the application launcher for your user, run `./install.sh`
(see the README). To copy the program into a prefix instead:

```sh
cmake --install build --prefix ~/.local     # or: sudo cmake --install build
```

## Tests

```sh
./build/verxgine_tests                 # perft, SAN, FEN, game-end rules, PGN
./build/verxgine_tests divide 3 "<fen>" # per-move perft counts, for debugging
./build/verxgine_guitest -platform offscreen  # clicks and drags on the real board
./build/verxgine_enginetest -platform offscreen  # UCI, clocks, real and misbehaving engines
cd build && ctest                        # all of them
```

## Engines

Engines are stored in `~/.config/verxgine/engines.json`. On the first run VerXgine
fills it with the engines it finds: VerXhess and Blunderbuss in
`~/Claude's home/VerXhess-repo/`, and Stockfish below `~/stockfish/` and on `PATH`.
Game → New game picks the mode, your color, the engine and the time control
(fixed time per move, or a clock with increment). The last choices are remembered
in `~/.config/verxgine/VerXgine.conf`.

An engine loses the game if it plays an illegal move, crashes, runs out of time,
or (with a fixed time per move) does not answer within the move time + 5 s.
VerXhess is preloaded with Threads 4 and Hash 512.

Engines → Manage engines (Ctrl+E) adds an engine by its executable (it is named
after its UCI `id name`), removes or renames engines, and sets arguments and the
working folder. The UCI options form is built from what the engine reports:
spin → number field, check → checkbox, combo → list, string → text field (with a
file picker for paths), button → "press when the engine starts". Options that
differ from the engine's default show in bold cyan and are saved; the others are
left to the engine. Changes apply from the next game.

While a game runs you see:
- an **eval bar** left of the board (White's view; the orange line marks equal,
  the white part grows when White is better). Browsing back shows the evaluation
  of that moment;
- **engine output** per engine: depth, eval, time, nodes and the main line in SAN
  (hover a line to see it in full);
- the **engine debug** panel (Ctrl+D) with every raw UCI line: `>` sent to the
  engine (cyan), `<` received, stderr in orange, problems in red. `W`/`B` tells two
  copies of the same engine apart; "Hide info lines" leaves just the protocol.

## Search tree (VerXhess)

View → Search tree (Ctrl+T) opens a panel that draws VerXhess's search tree
live, after every finished depth. While the panel is open, VerXgine turns on
VerXhess's `ShowTree` option (other engines don't have it and send no tree).

- The middle circle is the position on the board; each ring outwards is one
  more ply, each circle a position, each line a move.
- Color = score for the engine: orange worse, grey even, cyan better.
  Filled = exact score, ring = cut off early by alpha-beta.
  Size = positions searched below it. Yellow = the main line.
- Hover a circle for its line, score and node count.

## Pieces and board

- **View → Pieces:** six built-in sets (Cburnett, Chessnut, Fantasy, Spatial,
  Celtic, Shapes), each shown with its white knight.
- **Your own sets:** View → Pieces → **Add piece set from folder**, or drop the
  folder on the window. The folder needs 12 SVG or PNG files named like `wK.svg`
  / `bN.png` or `white_king.svg` / `Black-Knight.png`. They are copied to
  `~/.config/verxgine/pieces/` and listed under "Own sets".
- **View → Board:** Grey, High contrast, Wood, Green, Coral. All are bright, with
  no dark blue or violet.
- Your choices are remembered.
- Licenses of the built-in sets, and why other sets were left out:
  [`resources/pieces/README.md`](resources/pieces/README.md).

## Analysis

- **Analysis → Analyze** (Ctrl+L) lets an engine think about the shown position
  without a time limit (`go infinite`). It starts over whenever the position
  changes: a move on the board, ← →, a click in the move list.
- **Walk through a game:** load a PGN (Ctrl+O), turn on Analyze, and step through
  it; the eval bar, the "Analysis" panel and an **orange arrow** (Analysis →
  Best move arrow) show what the engine thinks of each position.
- **Analysis → Engine** picks the engine (VerXhess when installed, else the first).
- Checkmate, stalemate and positions that are not legal chess (anarchy) are not
  sent to the engine; the panel says why.
- It runs after a game, in a loaded game and in You vs You. It is off while an
  engine plays, so the two do not share the processor.
- With the search tree panel open (Ctrl+T), VerXhess also draws its tree.
- An engine that does not answer `stop` within a second is restarted
  automatically (in games too); the debug panel says so.

## Matches

- **Game → New match** (Ctrl+Shift+N): two engines, the number of games, a time
  control (`1+0.1` = 1 minute plus 0.1 s a move, or `0.5s/move`) and, if you
  like, an opening file in EPD or FEN format, one position per line
  (for example VerXhess's `tools/openings.epd`).
- **Colors alternate** every game. With openings, each one is played twice,
  once with each engine as White; an even number of games keeps that fair.
- The **Match** panel shows the running score from engine A's view (wins, draws,
  losses), the **Elo difference with a 95 % margin**, the **LOS** (likelihood
  that A really is stronger) and one row per game.
- Every game is saved (Game → Save games automatically) with
  `[Event "VerXgine match"]` and its round number.
- **Game → Stop match**, Stop game, a new game or loading a PGN ends the
  match; the interrupted game does not count.

## Arrows and marks

- **Right-drag** from one square to another draws an arrow; a **right click**
  puts a ring on a square.
- **Colors:** no key = green, **Shift** = red, **Ctrl** = yellow, **Alt** = cyan.
- The same arrow or ring again removes it; in another color it changes color.
- A left click on the board, or the next move, clears them.

## Animation

- **Moves slide** to their square (about 0.2 s); a castling rook slides along,
  and a captured piece fades out. Moves you drag are not animated, since the
  piece is already where you dropped it.
- **Browsing** one move forward (→) slides the move in; one move back (←) slides
  it back, and a captured piece fades in again. Jumps (Home, End, a click in the
  move list) and new or loaded games just show the position.
- **Anarchy mode:** a move the rules forbid teleports. The piece shoots across in
  a bright yellow-white beam with a trail, and a ring bursts where it lands, on
  top of the red flash of its squares.
- **View → Animate moves** turns all of this off (remembered).

## Sounds

- **All sounds are PyChess's recordings** (GPL-3.0-or-later; KDE Knights uses
  the same move and capture files): move, capture, check, castling, and a game
  end that is a win, loss or draw seen from your side. Promotion and low time
  (when your clock goes under 10 s) use the move click. Origin, checksums and
  license: [`resources/sounds/LICENSE.md`](resources/sounds/LICENSE.md).
- Only if a recording is missing, VerXgine plays a fallback made by code
  (`src/audio/soundsynth.cpp`).
- Stepping forward through a game (→) plays each move's sound too.

View → Sound: **Sounds** on/off (Ctrl+M), **Volume** slider (letting go plays a
sample), and **Own sounds**: put files named `move`, `capture`, `check`,
`castle`, `promote`, `game-win`, `game-loss`, `game-draw` or `low-time` (`.wav`, `.ogg`, `.mp3`, `.flac`,
`.opus`) in `~/.config/verxgine/sounds/` to replace the built-in ones. "Copy
built-in sounds there" writes the built-in ones into a `built-in/` subfolder as
a starting point; `./build/verxgine --export-sounds DIR` does the same.
No sounds from chess.com or other non-free sources are used.

## Anarchy mode

Tick "Anarchy mode" in the New game dialog (any game mode). Then:

- Whatever move an engine sends is played, legal or not, as long as it moves one
  of its own pieces somewhere else. You may drag any of your pieces to any square
  too (a red frame while dragging means "illegal, but allowed"; cyan dots still
  show the legal moves).
- Illegal moves appear in **red** in the move list, in long notation (`Nb1xh7`,
  `e2-e8=Q`), and blink red on the board.
- Engines only ever get `position fen <fen>`, after every move, never a move list.
- Before each turn the referee checks the board: if the side to move can capture
  the enemy king, the referee does it (shown in orange with `(K)`) and that side
  wins by "king captured". A side with no king left loses.
- A pawn that lands on the first or last rank becomes a queen.
- Engines with an `IllegalEndsGame` option (Blunderbuss) get it set to `true`.
- Saved PGNs carry `[Variant "VerXgine anarchy"]`; the position after each
  illegal move is in a comment, since other programs cannot replay such moves.

`VERXGINE_ANARCHY_SOAK=12 ./build/verxgine_enginetest -platform offscreen anarchySoak`
plays real engines against Blunderbuss in anarchy mode and fails if any engine
chokes on a position.

## Saving games

Game → Save PGN (Ctrl+S) writes the current game, running or finished, to a
`.pgn` file; Game → Copy PGN (Ctrl+Shift+C) puts it on the clipboard. Engine
moves carry a comment `{eval/depth time}` (eval from White's side), e.g.
`{+0.56/13 0.59s}`. Humans are named "Human" in the tags.

**Every game is saved automatically** when it ends or is stopped (also when you
quit during a game): it is appended to `~/.local/share/verxgine/games.pgn`.
Game → Open saved games lists them; Game → Save games automatically turns it off.

## Loading games and positions

- Game → Load PGN (Ctrl+O), or drop a `.pgn` file on the window. A file with
  several games asks which one. Loaded games are for browsing: the eval bar
  follows VerXgine's `{eval/depth}` comments, and anarchy games load back with
  their illegal moves and referee captures.
- Game → Copy FEN (Ctrl+Alt+C) copies the position on the board (the browsed one).
- Game → Paste FEN (Ctrl+Alt+V) sets up a position for You vs You. A position
  that is not legal chess (two kings, no king, a pawn on the last rank, ...) is
  offered in anarchy mode. Game → New game then offers "The position on the board"
  as the start, to play it against an engine.

## Controls

- Click a piece, then a target square, or drag it. Cyan dots show the legal moves.
- Promotion: a picker opens on the promotion square; click outside it to cancel.
- Left/Right, Home/End or a click in the move list browse the game. While browsing,
  the board is read-only (press End to get back to the game).
- Ctrl+F flips the board, Ctrl+D toggles the engine debug panel, Ctrl+N starts a new game.
- Game → Resign (Ctrl+R) in games with a human player.
- Ctrl+T opens the search tree panel, Ctrl+M turns sounds on or off.
- Help → Keyboard shortcuts (F1) lists them all. The window remembers its size and panels.

## Roadmap

1. Window, logo, dark theme, board with start position ✔
2. Rules module + perft tests ✔
3. You vs You with click and drag moves ✔
4. UCI engines, You vs Engine ✔
5. Engine vs Engine, clocks, eval bar, engine output, debug panel ✔
6. Engine manager with options ✔
7. Anarchy mode ✔
8. PGN save/load, FEN copy/paste, polish ✔
9. Extras: search tree panel ✔, sounds ✔, piece sets and board themes ✔, animation ✔,
   arrows ✔, analysis mode ✔, matches ✔, opening names, take back

## Layout

| Path | Contents |
|------|----------|
| `src/chess/` | Rules module (board, FEN, move generation, SAN, PGN). No Qt. |
| `src/uci/` | UCI engine process, engine list (JSON) |
| `src/game/` | Game controller (turns, engines, clocks, browsing), time controls |
| `src/ui/` | Board widget, move list, main window, theme, dialogs |
| `resources/pieces/` | Piece sets, one folder each with its license (see `README.md` there) |
| `resources/sounds/` | PyChess sounds (see `LICENSE.md` there) |
| `src/audio/` | Sound player and the code-made fallback sounds |
| `tests/` | Rules tests (`verxgine_tests`), GUI tests (`verxgine_guitest`) |

## License

GPL-3.0-or-later. Copyright © 2026 redstoneilike44-code. See `LICENSE`.
Piece sets by Colin M.L. Burnett (GPL-2.0-or-later), Alexis Luengas (Apache-2.0),
Maurizio Monge (MIT) and flugsio (CC-BY-SA-4.0): see `resources/pieces/README.md`.
Sounds from PyChess (GPL-3.0-or-later): see `resources/sounds/LICENSE.md`.
