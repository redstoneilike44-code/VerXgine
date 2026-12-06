// One place for every color, so the colorblind-safe palette stays consistent.
// Rule: anything that carries meaning is bright and high-contrast; never dark blue or violet.
#pragma once

#include <QColor>
#include <QString>

class QApplication;

namespace theme {

inline const QColor Background{0x12, 0x12, 0x12};
inline const QColor Panel{0x1c, 0x1c, 0x1c};
inline const QColor PanelBorder{0x33, 0x33, 0x33};
inline const QColor Text{0xec, 0xec, 0xec};
inline const QColor TextDim{0xa8, 0xa8, 0xa8};

inline const QColor LightSquare{0xdc, 0xdc, 0xdc};
inline const QColor DarkSquare{0x8e, 0x8e, 0x8e};

inline const QColor Cyan{0x00, 0xe5, 0xff};    // legal move dots, drop target
// Last move: a translucent yellow tint, as on Lichess and chess.com. The square's
// own light/dark grey shows through, so the board pattern stays readable.
inline const QColor LastMove{0xf6, 0xf6, 0x69, 128};
inline const QColor Red{0xff, 0x3b, 0x3b};     // check, illegal moves
inline const QColor Orange{0xff, 0x9f, 0x1a};  // selected piece
inline const QColor Yellow{0xff, 0xe0, 0x3d};  // running clock

void apply(QApplication &app);

} // namespace theme
