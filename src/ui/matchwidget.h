// The Match panel: the running score from engine A's view (wins, draws,
// losses, Elo with a 95 % margin, LOS) and one row per game.
#pragma once

#include "game/match.h"

#include <QWidget>

class QLabel;
class QTableWidget;

class MatchWidget : public QWidget {
    Q_OBJECT
public:
    explicit MatchWidget(QWidget *parent = nullptr);

    // `running`: the game in progress (number played() + 1), or none.
    void show(const Match &match, bool running, const QString &state = {});
    QString scoreText() const;
    int rowCount() const;

private:
    QLabel *title_, *score_, *state_;
    QTableWidget *table_;
};
