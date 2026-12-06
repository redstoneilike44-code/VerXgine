// A game: start position, the moves played, and the rules that need history
// (threefold repetition) or decide the result.
#pragma once

#include "chess/position.h"

#include <string>
#include <vector>

namespace chess {

enum class Result { Unfinished, WhiteWins, BlackWins, Draw };

enum class Termination {
    None,
    // Decided by the rules, detected by Game itself:
    Checkmate, Stalemate, FiftyMoves, Threefold, InsufficientMaterial,
    // Decided outside the board, set by whoever runs the game:
    Timeout, Resignation, IllegalMove, KingCaptured, NoKing, EngineError, Adjourned,
};

std::string resultString(Result r);         // "1-0", "0-1", "1/2-1/2", "*"
Result parseResult(const std::string &s);
std::string terminationText(Termination t); // human-readable, e.g. "checkmate"

struct PlayedMove {
    Move move;
    std::string san;
    bool legal = true;  // false only for moves forced through in anarchy mode
};

class Game {
public:
    explicit Game(const Position &start = Position());

    void reset(const Position &start);
    const Position &startPosition() const { return positions_.front(); }
    const Position &position() const { return positions_.back(); }
    // Position after `ply` half-moves (0 = start position).
    const Position &positionAt(int ply) const { return positions_.at(ply); }

    const std::vector<PlayedMove> &moves() const { return moves_; }
    int plyCount() const { return int(moves_.size()); }

    // Plays a legal move; returns false (and changes nothing) if it is illegal
    // or the game is already over.
    bool play(const Move &m);
    // Appends an already computed position (used by anarchy mode for moves the
    // normal rules cannot express). The rule-based result is still checked.
    void playForced(const Move &m, const std::string &san, bool legal, const Position &after);

    // Drops every move after `ply`, e.g. to continue from an earlier position.
    void truncate(int ply);

    Result result() const { return result_; }
    Termination termination() const { return termination_; }
    bool isOver() const { return result_ != Result::Unfinished; }
    void setResult(Result r, Termination t);

private:
    void updateStatus();

    std::vector<Position> positions_;
    std::vector<std::string> keys_;  // repetition keys, parallel to positions_
    std::vector<PlayedMove> moves_;
    Result result_ = Result::Unfinished;
    Termination termination_ = Termination::None;
};

} // namespace chess
