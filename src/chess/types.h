// Basic chess types shared by the rules module and the GUI.
#pragma once

#include <cstdint>
#include <string>

namespace chess {

enum Color : int { White = 0, Black = 1 };
inline Color opposite(Color c) { return c == White ? Black : White; }

enum PieceType : int { NoType = 0, Pawn, Knight, Bishop, Rook, Queen, King };

// A piece is stored as one byte so the board can be a plain array of 64.
enum Piece : std::uint8_t {
    NoPiece = 0,
    WPawn = 1, WKnight, WBishop, WRook, WQueen, WKing,
    BPawn = 9, BKnight, BBishop, BRook, BQueen, BKing,
};

inline Piece makePiece(Color c, PieceType t) { return Piece((c == Black ? 8 : 0) | t); }
inline PieceType typeOf(Piece p) { return PieceType(p & 7); }
inline Color colorOf(Piece p) { return (p & 8) ? Black : White; }

// Squares: a1 = 0, b1 = 1, ..., h8 = 63. -1 means "no square".
using Square = int;
constexpr Square NoSquare = -1;
inline int fileOf(Square s) { return s & 7; }
inline int rankOf(Square s) { return s >> 3; }
inline Square makeSquare(int file, int rank) { return rank * 8 + file; }
inline bool onBoard(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }

std::string squareName(Square s);
Square parseSquare(const std::string &name);  // NoSquare if invalid

char pieceToChar(Piece p);   // 'P', 'n', ... or '.' for empty
Piece charToPiece(char c);   // NoPiece if not a piece letter

enum CastlingRight : int { WhiteOO = 1, WhiteOOO = 2, BlackOO = 4, BlackOOO = 8 };

// A move is just from/to plus an optional promotion piece; everything else
// (capture, castling, en passant) follows from the position it is played in.
struct Move {
    Square from = NoSquare;
    Square to = NoSquare;
    PieceType promotion = NoType;

    bool isNull() const { return from == NoSquare; }
    bool operator==(const Move &o) const
    {
        return from == o.from && to == o.to && promotion == o.promotion;
    }
    bool operator!=(const Move &o) const { return !(*this == o); }

    std::string uci() const;                   // "e2e4", "e7e8q", "0000" for null
    static Move fromUci(const std::string &s); // null Move if malformed
};

} // namespace chess
