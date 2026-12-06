#include "ui/pieceset.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace chess;

namespace {

const QStringList Formats = {"svg", "png"};
const char *const TypeNames[] = {"", "pawn", "knight", "bishop", "rook", "queen", "king"};
const char TypeLetters[] = "?PNBRQK";

struct BuiltIn { const char *id, *name, *credit; };
// Only sets whose license works with GPL-3.0-or-later (see resources/pieces/README.md).
const BuiltIn BuiltIns[] = {
    {"cburnett", "Cburnett", "Colin M.L. Burnett · GPL-2.0-or-later"},
    {"chessnut", "Chessnut", "Alexis Luengas · Apache-2.0"},
    {"fantasy", "Fantasy", "Maurizio Monge · MIT"},
    {"spatial", "Spatial", "Maurizio Monge · MIT"},
    {"celtic", "Celtic", "Maurizio Monge · MIT"},
    {"shapes", "Shapes", "flugsio · CC-BY-SA-4.0"},
};

// All the names a piece's file may have, lower case, without extension.
QStringList namesFor(Piece p)
{
    const QString c = colorOf(p) == White ? "w" : "b", color = colorOf(p) == White ? "white" : "black";
    const QString letter = QString(QChar(TypeLetters[typeOf(p)])).toLower(), type = TypeNames[typeOf(p)];
    return {c + letter, color + type, color + '-' + type, color + '_' + type, color + ' ' + type,
            letter + c, type + '-' + color, type + '_' + color};
}

} // namespace

QList<PieceSet> PieceSet::builtIn()
{
    QList<PieceSet> sets;
    for (const BuiltIn &b : BuiltIns) {
        PieceSet s;
        s.id = b.id;
        s.name = b.name;
        s.credit = b.credit;
        for (Color c : {White, Black})
            for (int t = Pawn; t <= King; ++t)
                s.files[makePiece(c, PieceType(t))] = QStringLiteral(":/resources/pieces/%1/%2%3.svg")
                                                         .arg(b.id, c == White ? "w" : "b", QChar(TypeLetters[t]));
        sets << s;
    }
    return sets;
}

QString PieceSet::userDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/verxgine/pieces";
}

QList<PieceSet> PieceSet::ownSets()
{
    QList<PieceSet> sets;
    const QDir dir(userDirectory());
    for (const QFileInfo &fi : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase))
        if (auto s = fromFolder(fi.absoluteFilePath()))
            sets << *s;
    return sets;
}

PieceSet PieceSet::byId(const QString &id)
{
    const QList<PieceSet> sets = all();
    for (const PieceSet &s : sets)
        if (s.id == id)
            return s;
    return sets.first();
}

std::optional<PieceSet> PieceSet::fromFolder(const QString &path, QStringList *missing)
{
    // Index the folder's image files by lower-case base name.
    QHash<QString, QString> byName;
    const QDir dir(path);
    for (const QFileInfo &fi : dir.entryInfoList(QDir::Files))
        if (Formats.contains(fi.suffix().toLower()))
            byName.insert(fi.completeBaseName().toLower(), fi.absoluteFilePath());
    PieceSet s;
    s.id = "own:" + dir.dirName();  // never the same as a built-in id, whatever the folder is called
    s.name = dir.dirName();
    s.own = true;
    QStringList notFound;
    for (Color c : {White, Black})
        for (int t = Pawn; t <= King; ++t) {
            const Piece p = makePiece(c, PieceType(t));
            for (const QString &n : namesFor(p))
                if (byName.contains(n)) {
                    s.files[p] = byName.value(n);
                    break;
                }
            if (s.files[p].isEmpty())
                notFound << namesFor(p).first() + " (" + namesFor(p).at(1) + ")";
        }
    if (missing)
        *missing = notFound;
    if (!notFound.isEmpty())
        return std::nullopt;
    return s;
}

std::optional<PieceSet> PieceSet::import(const QString &src, QString *error)
{
    QStringList missing;
    auto set = fromFolder(src, &missing);
    if (!set) {
        *error = "These pieces are missing: " + missing.join(", ")
                 + ". Name the files like wK.svg / bN.png or white_king.svg / black-knight.png.";
        return std::nullopt;
    }
    // Copy only the 12 piece files, into a folder named after the source (made unique).
    QString name = QDir(src).dirName().replace(QRegularExpression("[^A-Za-z0-9 ._-]+"), "_");
    if (name.isEmpty())
        name = "pieces";
    QString target = userDirectory() + '/' + name;
    for (int n = 2; QFileInfo::exists(target); ++n)
        target = userDirectory() + '/' + name + '-' + QString::number(n);
    if (!QDir().mkpath(target)) {
        *error = "cannot create " + target;
        return std::nullopt;
    }
    for (Color c : {White, Black})
        for (int t = Pawn; t <= King; ++t) {
            const QString from = set->files[makePiece(c, PieceType(t))];
            const QString to = QStringLiteral("%1/%2%3.%4").arg(target, c == White ? "w" : "b", QChar(TypeLetters[t]),
                                                               QFileInfo(from).suffix().toLower());
            if (!QFile::copy(from, to)) {
                *error = "cannot copy " + from;
                return std::nullopt;
            }
        }
    return fromFolder(target);
}
