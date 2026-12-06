#include "chess/position.h"

#include <sstream>

namespace chess {

std::string squareName(Square s)
{
    if (s < 0 || s > 63)
        return "-";
    return {char('a' + fileOf(s)), char('1' + rankOf(s))};
}

Square parseSquare(const std::string &name)
{
    if (name.size() != 2)
        return NoSquare;
    int f = name[0] - 'a', r = name[1] - '1';
    return onBoard(f, r) ? makeSquare(f, r) : NoSquare;
}

char pieceToChar(Piece p)
{
    static const char *letters = ".PNBRQK";
    if (p == NoPiece)
        return '.';
    char c = letters[typeOf(p)];
    return colorOf(p) == Black ? char(c - 'A' + 'a') : c;
}

Piece charToPiece(char c)
{
    switch (c) {
    case 'P': return WPawn;   case 'p': return BPawn;
    case 'N': return WKnight; case 'n': return BKnight;
    case 'B': return WBishop; case 'b': return BBishop;
    case 'R': return WRook;   case 'r': return BRook;
    case 'Q': return WQueen;  case 'q': return BQueen;
    case 'K': return WKing;   case 'k': return BKing;
    default:  return NoPiece;
    }
}

std::string Move::uci() const
{
    if (isNull())
        return "0000";
    std::string s = squareName(from) + squareName(to);
    if (promotion != NoType)
        s += "?pnbrqk"[promotion];
    return s;
}

Move Move::fromUci(const std::string &s)
{
    if (s.size() < 4 || s.size() > 5)
        return {};
    Move m{parseSquare(s.substr(0, 2)), parseSquare(s.substr(2, 2)), NoType};
    if (m.from == NoSquare || m.to == NoSquare)
        return {};
    if (s.size() == 5) {
        switch (s[4]) {
        case 'q': case 'Q': m.promotion = Queen; break;
        case 'r': case 'R': m.promotion = Rook; break;
        case 'b': case 'B': m.promotion = Bishop; break;
        case 'n': case 'N': m.promotion = Knight; break;
        default: return {};
        }
    }
    return m;
}

const char *const Position::StartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

Position::Position()
{
    setFen(StartFen);
}

bool Position::setFen(const std::string &fen)
{
    std::istringstream in(fen);
    std::string placement, side, castling = "-", ep = "-";
    int halfmove = 0, fullmove = 1;
    if (!(in >> placement >> side))
        return false;
    // Clocks and the optional fields are often missing in hand-written FENs; tolerate that.
    in >> castling >> ep >> halfmove >> fullmove;

    std::array<Piece, 64> board{};
    int file = 0, rank = 7;
    for (char c : placement) {
        if (c == '/') {
            if (file != 8)
                return false;
            file = 0;
            if (--rank < 0)
                return false;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
            if (file > 8)
                return false;
        } else {
            Piece p = charToPiece(c);
            if (p == NoPiece || file > 7)
                return false;
            board[makeSquare(file++, rank)] = p;
        }
    }
    if (rank != 0 || file != 8)
        return false;
    if (side != "w" && side != "b")
        return false;

    int rights = 0;
    if (castling != "-") {
        for (char c : castling) {
            switch (c) {
            case 'K': rights |= WhiteOO; break;
            case 'Q': rights |= WhiteOOO; break;
            case 'k': rights |= BlackOO; break;
            case 'q': rights |= BlackOOO; break;
            default: return false;
            }
        }
    }

    Square epSq = NoSquare;
    if (ep != "-" && (epSq = parseSquare(ep)) == NoSquare)
        return false;

    board_ = board;
    side_ = side == "w" ? White : Black;
    castling_ = rights;
    ep_ = epSq;
    halfmove_ = halfmove < 0 ? 0 : halfmove;
    fullmove_ = fullmove < 1 ? 1 : fullmove;
    return true;
}

std::string Position::fen() const
{
    std::string out;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Piece p = board_[makeSquare(file, rank)];
            if (p == NoPiece) {
                ++empty;
                continue;
            }
            if (empty)
                out += char('0' + empty), empty = 0;
            out += pieceToChar(p);
        }
        if (empty)
            out += char('0' + empty);
        if (rank)
            out += '/';
    }
    out += side_ == White ? " w " : " b ";
    std::string c;
    if (castling_ & WhiteOO) c += 'K';
    if (castling_ & WhiteOOO) c += 'Q';
    if (castling_ & BlackOO) c += 'k';
    if (castling_ & BlackOOO) c += 'q';
    out += c.empty() ? "-" : c;
    out += ' ' + squareName(ep_);
    out += ' ' + std::to_string(halfmove_) + ' ' + std::to_string(fullmove_);
    return out;
}

} // namespace chess
