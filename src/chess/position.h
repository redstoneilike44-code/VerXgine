// A chess position: piece placement plus the state FEN carries, and the
// rules that depend only on the position (move generation, check).
#pragma once

#include "chess/types.h"

#include <array>
#include <string>
#include <vector>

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

    // --- Rules ---------------------------------------------------------------
    Square kingSquare(Color c) const;  // NoSquare if that side has no king
    bool isAttacked(Square s, Color by) const;
    bool inCheck() const;              // is the side to move in check?

    std::vector<Move> legalMoves() const;
    void legalMoves(std::vector<Move> &out) const;
    bool isLegal(const Move &m) const;
    bool hasLegalMoves() const;

    // Plays a move without checking legality; the caller must pass a legal move.
    void makeMove(const Move &m);
    // Copy-make helper: the position after m.
    Position after(const Move &m) const;

    bool isCapture(const Move &m) const;
    bool isInsufficientMaterial() const;

    // Identifies a position for repetition: placement, side, castling, and the
    // en passant square only when an en passant capture is actually legal.
    std::string repetitionKey() const;

private:
    void pseudoMoves(std::vector<Move> &out) const;
    void addPawnMoves(Square from, std::vector<Move> &out) const;
    void addCastling(std::vector<Move> &out) const;
    bool leavesKingSafe(const Move &m) const;

    std::array<Piece, 64> board_{};
    Color side_ = White;
    int castling_ = 0;
    Square ep_ = NoSquare;
    int halfmove_ = 0;
    int fullmove_ = 1;
};

} // namespace chess
