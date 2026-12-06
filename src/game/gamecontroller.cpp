#include "game/gamecontroller.h"

using namespace chess;

GameController::GameController(QObject *parent) : QObject(parent) {}

void GameController::newGame(const Position &start)
{
    game_.reset(start);
    viewPly_ = 0;
    emit movesChanged();
    emit viewChanged();
    if (game_.isOver())  // e.g. a pasted FEN that is already mate
        emit gameOver();
}

void GameController::setViewPly(int ply)
{
    ply = qBound(0, ply, game_.plyCount());
    if (ply == viewPly_)
        return;
    viewPly_ = ply;
    emit viewChanged();
}

bool GameController::isHumanToMove() const
{
    return mode_ == Mode::HumanVsHuman;
}

std::vector<Move> GameController::humanMoves() const
{
    // Moving while browsing an old position would silently rewrite history, so it is not allowed.
    if (!isAtLatestPly() || game_.isOver() || !isHumanToMove())
        return {};
    return game_.position().legalMoves();
}

bool GameController::playHumanMove(const Move &m)
{
    if (!isAtLatestPly() || !isHumanToMove() || !game_.play(m))
        return false;
    afterMove();
    return true;
}

void GameController::afterMove()
{
    viewPly_ = game_.plyCount();
    emit movesChanged();
    emit viewChanged();
    if (game_.isOver())
        emit gameOver();
}

QString GameController::statusText() const
{
    if (!game_.isOver())
        return game_.position().sideToMove() == White ? "White to move" : "Black to move";
    QString result = QString::fromStdString(resultString(game_.result()));
    QString reason = QString::fromStdString(terminationText(game_.termination()));
    QString who;
    switch (game_.result()) {
    case Result::WhiteWins: who = "White wins"; break;
    case Result::BlackWins: who = "Black wins"; break;
    default: who = "Draw"; break;
    }
    return reason.isEmpty() ? QStringLiteral("%1  ·  %2").arg(result, who)
                            : QStringLiteral("%1  ·  %2 by %3").arg(result, who, reason);
}
