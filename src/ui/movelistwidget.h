// Move list in two columns (White, Black); clicking a move shows that position.
#pragma once

#include "chess/game.h"

#include <QTableWidget>

class MoveListWidget : public QTableWidget {
    Q_OBJECT
public:
    explicit MoveListWidget(QWidget *parent = nullptr);

    // `refereeMoves` (optional, per ply): moves the anarchy referee played.
    void setGame(const chess::Game &game, const std::vector<bool> &refereeMoves = {});
    void setCurrentPly(int ply);  // 0 = start position, nothing highlighted

signals:
    void plyClicked(int ply);

private:
    int plyOffset_ = 0;  // 1 when the game starts with Black to move
    bool updating_ = false;
};
