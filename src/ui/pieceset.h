// Piece sets: the built-in ones (resources/pieces/<id>, each with its license)
// and the user's own folders of SVG or PNG pieces in userDirectory().
#pragma once

#include "chess/types.h"

#include <QList>
#include <QString>

#include <array>
#include <optional>

struct PieceSet {
    QString id;      // "cburnett"; own sets: "own:<folder name>"
    QString name;    // shown in the menu
    QString credit;  // "Colin M.L. Burnett, GPL-2.0-or-later"; empty for own sets
    bool own = false;
    std::array<QString, 15> files;  // per chess::Piece value; ":/..." for built-in ones

    QString file(chess::Piece p) const { return files[p]; }

    static constexpr const char *DefaultId = "cburnett";
    static QList<PieceSet> builtIn();
    // Own sets: ~/.config/verxgine/pieces/<name>/, each with all 12 pieces.
    static QString userDirectory();
    static QList<PieceSet> ownSets();
    static QList<PieceSet> all() { return builtIn() + ownSets(); }
    static PieceSet byId(const QString &id);  // falls back to the default set

    // Reads a folder of pieces. File names may be "wK.svg", "bn.png",
    // "white_king.svg", "Black-Knight.png", ... (case does not matter).
    // `missing` gets the pieces that could not be found.
    static std::optional<PieceSet> fromFolder(const QString &dir, QStringList *missing = nullptr);
    // Copies a folder of pieces into userDirectory() (as a new set) and returns it.
    static std::optional<PieceSet> import(const QString &dir, QString *error);
};
