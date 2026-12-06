// Live output of one engine: a summary line (depth, eval, nodes, speed) and
// a table of its search lines with the principal variation in SAN.
#pragma once

#include "chess/position.h"
#include "uci/uciengine.h"

#include <QWidget>

class QLabel;
class QTableWidget;

class EngineOutputWidget : public QWidget {
    Q_OBJECT
public:
    explicit EngineOutputWidget(QWidget *parent = nullptr);

    void setEngine(const QString &name, chess::Color side);
    void clear();
    // Analysis panel: a plain title, and a note in place of the lines (e.g. "checkmate").
    void setTitle(const QString &title);
    void showNote(const QString &note);
    QString summaryText() const;
    int lineCount() const;
    // `root` is the position the engine is searching; a new root starts a new table.
    void addInfo(const SearchInfo &info, const chess::Position &root, int ply);

private:
    QLabel *title_;
    QLabel *summary_;
    QTableWidget *table_;
    chess::Color side_ = chess::White;
    int ply_ = -1;
};

// Shared formatting, also used by the PGN comments later.
QString formatNodes(qint64 n);                     // "6.3M", "245k", "812"
QString pvToSan(chess::Position pos, const QStringList &pv, int maxMoves = 16);
