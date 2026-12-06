# Sounds

| File | Taken from | Original name |
|---|---|---|
| `move.wav` | PyChess | `sounds/move1.wav` |
| `capture.wav` | PyChess | `sounds/capture1.wav` |
| `check.wav` | PyChess | `sounds/check1.wav` |
| `castle.wav` | PyChess | `sounds/castle.wav` |
| `game-win.wav` | PyChess | `sounds/win1.wav` |
| `game-loss.wav` | PyChess | `sounds/lose1.wav` |
| `game-draw.wav` | PyChess | `sounds/draw1.wav` |

- **Source:** https://github.com/pychess/pychess, commit
  `d434d37d35736601cd8c384c8947ad4e06921f8d`. The files are unchanged.
  - sha256 `move.wav`: `6cced7464f9f1d6882df733971957c8f0a3d9b0fba01ee74b4ba9bc3e8d35272`
  - sha256 `capture.wav`: `350c3b66eb03f5d8039e3944a7a945a5ac9c8a37d58df71cfb6c7cbddc8fcaa4`
  - sha256 `check.wav`: `ee38593c1fb2090f66bd80936fb01be2a97659a0b27d58ed2538cfb9c0e4b4c5`
  - sha256 `castle.wav`: `af72c88f87141a4a82e876bfb9c3a60628b8f528c7f85bd3638bf948e0964bcc`
  - sha256 `game-win.wav`: `2bcbc9cd9573eb985294c27fb1faa3c28b9b509365458dc8aa8cc6b6812394af`
  - sha256 `game-loss.wav`: `e3e9c1bf6e80e1c6517d230cdad29563dcf50453bac0736a259e0686a1253878`
  - sha256 `game-draw.wav`: `7be1c72a64cfc1ff26d96a08044d69291f6797ad1ea649c700038901c9db5062`
- **Copyright:** © 2006 Thomas Dybdahl Ahle and the PyChess authors.
- **License:** GPL-3.0-or-later.
  - PyChess's `LICENSE` is the GPL version 3 text.
  - Its `debian/copyright` lists `Files: *` as "Copyright: © 2006 Thomas Dybdahl
    Ahle, License: GPL-3+", with no separate entry for the sounds.
  - Its `ARTISTS` file credits other authors only for two other sounds (the alarm
    and the "success" sound), which VerXgine does not use.
- **History:** all seven came into PyChess's GitHub history with the 2014 import
  of the older repository (commit `e1b3b2af`), so the history does not show who
  recorded them first. None of them is among the sounds that `ARTISTS` credits
  to other authors.
- **Also used by KDE Knights (move and capture only):** its `sounds/README` says "Sound files taken from
  pychess". Its `sounds/LICENSE` is the GPL-3.0 text. Its `.ogg` copies are
  byte-identical to PyChess's.

The full license text is in [`../../LICENSE`](../../LICENSE) (GPL-3.0), the same
license VerXgine uses.

## How VerXgine uses them

- **Promotion and low time:** play `move.wav` too.
- **Game end:** plays `game-win`, `game-loss` or `game-draw`, seen from your side
  of the board. A game between two engines, or between two humans on one board,
  ends with `game-win` when someone won.
- **Fallback:** if a file is missing, VerXgine plays a sound made by code at
  startup (`src/audio/soundsynth.cpp`). Those are no third-party work.
