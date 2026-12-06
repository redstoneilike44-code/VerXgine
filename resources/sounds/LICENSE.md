# Sounds

| File | Taken from | Original name |
|---|---|---|
| `move.wav` | PyChess | `sounds/move1.wav` |
| `capture.wav` | PyChess | `sounds/capture1.wav` |

- **Source:** https://github.com/pychess/pychess, commit
  `d434d37d35736601cd8c384c8947ad4e06921f8d`. The files are unchanged.
  - sha256 `move.wav`: `6cced7464f9f1d6882df733971957c8f0a3d9b0fba01ee74b4ba9bc3e8d35272`
  - sha256 `capture.wav`: `350c3b66eb03f5d8039e3944a7a945a5ac9c8a37d58df71cfb6c7cbddc8fcaa4`
- **Copyright:** © 2006 Thomas Dybdahl Ahle and the PyChess authors.
- **License:** GPL-3.0-or-later.
  - PyChess's `LICENSE` is the GPL version 3 text.
  - Its `debian/copyright` lists `Files: *` as "Copyright: © 2006 Thomas Dybdahl
    Ahle, License: GPL-3+", with no separate entry for the sounds.
  - Its `ARTISTS` file credits other authors only for two other sounds (the alarm
    and the "success" sound), which VerXgine does not use.
- **Also used by KDE Knights:** its `sounds/README` says "Sound files taken from
  pychess". Its `sounds/LICENSE` is the GPL-3.0 text. Its `.ogg` copies are
  byte-identical to PyChess's.

The full license text is in [`../../LICENSE`](../../LICENSE) (GPL-3.0), the same
license VerXgine uses.

Sounds without a file here (check, castling, promotion, game end, low time) are
made by code at startup (`src/audio/soundsynth.cpp`), and are no third-party work.
