# Piece sets

VerXgine is GPL-3.0-or-later. Every set here has a license that may be combined
with it; the license text is in the set's folder. The images are unchanged
unless noted.

| Folder | Author | License | License text | Taken from |
|---|---|---|---|---|
| `cburnett/` | Colin M.L. Burnett | GPL-2.0-or-later (used as GPL-3.0-or-later) | `cburnett/LICENSE`, `cburnett/GPL-2.0.txt` | python-chess 1.11.2 (Wikimedia Commons originals); each `<g>` wrapped in a standalone SVG |
| `chessnut/` | Alexis Luengas, © 2015 | Apache-2.0 | `chessnut/Apache-2.0.txt`, `chessnut/COPYRIGHT.txt` | github.com/LexLuengas/chessnut-pieces @ `2b8eaf14a31edad7e9deb53b1473e1d4857868a9` |
| `fantasy/`, `spatial/`, `celtic/` | Maurizio Monge | MIT | `LICENSE-MIT.txt` in each folder | Colored versions from github.com/lichess-org/lila `public/piece/` @ `3e63b616e06d8fe01321ba10ebbdfbb7b81b1468`; originals and license: github.com/maurimo/chess-art @ `18baed27e8a2a721f1d60e7e27452166b3e20c1b` |
| `shapes/` | flugsio (Jimmie Elvenmark) | CC-BY-SA-4.0 (one-way compatible with GPLv3, as declared by Creative Commons) | `shapes/CC-BY-SA-4.0.html` | github.com/flugsio/chess_shapes @ `445c183dceb14f1c4543f5d970757d20ff899b07` |

How the licenses were checked (December 2026):

- **chessnut:** the repository's own `LICENSE.txt` (Apache License 2.0) and
  `COPYRIGHT.txt` ("Copyright 2015 Alexis Luengas"). It has no NOTICE file.
- **fantasy, spatial, celtic:** chess-art's own `LICENSE` ("MIT License,
  Copyright (c) Maurizio Monge"). Its README says "I am licensing these
  artworks with the MIT license". Lichess's `COPYING.md` lists the colored
  versions under the same MIT license.
- **shapes:** the repository's own `LICENSE.html` (Creative Commons
  Attribution-ShareAlike 4.0 International).

Sets considered and left out:

- **Most Lichess sets** (california, cardinal, maestro, staunty, ...): CC BY-NC-SA,
  "non-commercial", which is not compatible with the GPL.
- **alpha, companion, leipzig, chess7:** "freeware" or personal use only.
- **mpchess:** Lichess lists it as GPLv3+, but its own README says "LaTeX
  Project Public License 1.3c", which is not GPL-compatible.
- **merida:** Lichess lists it as GPLv2+, but there is no upstream license
  file, and the original Merida font was distributed as "freeware".

Own piece sets (View → Pieces → Add piece set from folder) are copied to
`~/.config/verxgine/pieces/` and are not part of VerXgine.
