// A chess position: piece placement plus the state FEN carries.
#pragma once

#include "chess/types.h"

#include <array>
#include <string>

namespace chess {

class Position {
public:
    static const char *const StartFen;

    Position();  // the standard start position

    // Returns false (and leaves the position unchanged) if the FEN is malformed.
    bool setFen(const std::string &fen);
    std::string fen() const;

    Piece at(Square s) const { return board_[s]; }
    void set(Square s, Piece p) { board_[s] = p; }

    Color sideToMove() const { return side_; }
    int castlingRights() const { return castling_; }
    Square epSquare() const { return ep_; }
    int halfmoveClock() const { return halfmove_; }
    int fullmoveNumber() const { return fullmove_; }

private:
    std::array<Piece, 64> board_{};
    Color side_ = White;
    int castling_ = 0;
    Square ep_ = NoSquare;
    int halfmove_ = 0;
    int fullmove_ = 1;
};

} // namespace chess
