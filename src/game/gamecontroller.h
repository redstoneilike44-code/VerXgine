// Runs a game: who is to move, which moves a human may make, and which
// position the user is looking at. The UI only talks to the game through this.
#pragma once

#include "chess/game.h"

#include <QObject>
#include <QString>

class GameController : public QObject {
    Q_OBJECT
public:
    enum class Mode { HumanVsHuman, HumanVsEngine, EngineVsEngine };

    explicit GameController(QObject *parent = nullptr);

    const chess::Game &game() const { return game_; }
    Mode mode() const { return mode_; }

    void newGame(const chess::Position &start = chess::Position());

    // The ply shown on the board. Browsing back never changes the game itself.
    int viewPly() const { return viewPly_; }
    bool isAtLatestPly() const { return viewPly_ == game_.plyCount(); }
    void setViewPly(int ply);

    // Moves the user may make right now; empty while browsing or after the game ends.
    std::vector<chess::Move> humanMoves() const;
    bool playHumanMove(const chess::Move &m);

    // "White to move", "1-0 · White wins by checkmate", ...
    QString statusText() const;

signals:
    void movesChanged();  // a move was added or a new game started
    void viewChanged();   // the shown ply changed (also emitted after movesChanged)
    void gameOver();

private:
    bool isHumanToMove() const;
    void afterMove();

    chess::Game game_;
    Mode mode_ = Mode::HumanVsHuman;
    int viewPly_ = 0;
};
