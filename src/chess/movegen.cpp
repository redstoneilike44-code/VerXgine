// Move generation and the position-level rules. A simple 8x8 mailbox:
// far from the fastest approach, but easy to read and plenty fast for a GUI.
#include "chess/position.h"

#include <algorithm>
#include <cstdlib>

namespace chess {

namespace {

struct Dir { int df, dr; };

constexpr Dir KnightDirs[8] = {{1, 2}, {2, 1}, {-1, 2}, {-2, 1}, {1, -2}, {2, -1}, {-1, -2}, {-2, -1}};
constexpr Dir KingDirs[8] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
constexpr Dir RookDirs[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr Dir BishopDirs[4] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

// Castling rights that survive a move touching this square (king or rook home squares).
int rightsKeptAfterTouching(Square s)
{
    switch (s) {
    case 0:  return ~WhiteOOO;            // a1
    case 4:  return ~(WhiteOO | WhiteOOO); // e1
    case 7:  return ~WhiteOO;             // h1
    case 56: return ~BlackOOO;            // a8
    case 60: return ~(BlackOO | BlackOOO); // e8
    case 63: return ~BlackOO;             // h8
    default: return ~0;
    }
}

} // namespace

Square Position::kingSquare(Color c) const
{
    Piece k = makePiece(c, King);
    for (Square s = 0; s < 64; ++s)
        if (board_[s] == k)
            return s;
    return NoSquare;
}

bool Position::isAttacked(Square s, Color by) const
{
    const int f = fileOf(s), r = rankOf(s);

    // A pawn of `by` attacks s from one rank behind s (from by's point of view).
    int pr = by == White ? r - 1 : r + 1;
    for (int df : {-1, 1})
        if (onBoard(f + df, pr) && board_[makeSquare(f + df, pr)] == makePiece(by, Pawn))
            return true;

    for (const Dir &d : KnightDirs)
        if (onBoard(f + d.df, r + d.dr) && board_[makeSquare(f + d.df, r + d.dr)] == makePiece(by, Knight))
            return true;
    for (const Dir &d : KingDirs)
        if (onBoard(f + d.df, r + d.dr) && board_[makeSquare(f + d.df, r + d.dr)] == makePiece(by, King))
            return true;

    auto slider = [&](const Dir *dirs, PieceType t) {
        for (int i = 0; i < 4; ++i) {
            int nf = f + dirs[i].df, nr = r + dirs[i].dr;
            while (onBoard(nf, nr)) {
                Piece p = board_[makeSquare(nf, nr)];
                if (p != NoPiece) {
                    if (colorOf(p) == by && (typeOf(p) == t || typeOf(p) == Queen))
                        return true;
                    break;
                }
                nf += dirs[i].df;
                nr += dirs[i].dr;
            }
        }
        return false;
    };
    return slider(RookDirs, Rook) || slider(BishopDirs, Bishop);
}

bool Position::inCheck() const
{
    Square k = kingSquare(side_);
    return k != NoSquare && isAttacked(k, opposite(side_));
}

void Position::addPawnMoves(Square from, std::vector<Move> &out) const
{
    const int f = fileOf(from), r = rankOf(from);
    const int dir = side_ == White ? 1 : -1;
    const int startRank = side_ == White ? 1 : 6;
    const int lastRank = side_ == White ? 7 : 0;

    auto add = [&](Square to) {
        if (rankOf(to) == lastRank) {
            for (PieceType t : {Queen, Rook, Bishop, Knight})
                out.push_back({from, to, t});
        } else {
            out.push_back({from, to, NoType});
        }
    };

    if (onBoard(f, r + dir)) {
        Square one = makeSquare(f, r + dir);
        if (board_[one] == NoPiece) {
            add(one);
            Square two = makeSquare(f, r + 2 * dir);
            if (r == startRank && board_[two] == NoPiece)
                out.push_back({from, two, NoType});
        }
    }
    for (int df : {-1, 1}) {
        if (!onBoard(f + df, r + dir))
            continue;
        Square to = makeSquare(f + df, r + dir);
        Piece target = board_[to];
        if ((target != NoPiece && colorOf(target) != side_) || to == ep_)
            add(to);
    }
}

void Position::addCastling(std::vector<Move> &out) const
{
    const Color them = opposite(side_);
    const int base = side_ == White ? 0 : 56;
    const Square e = base + 4;
    if (board_[e] != makePiece(side_, King))
        return;
    const Piece rook = makePiece(side_, Rook);
    const int ooRight = side_ == White ? WhiteOO : BlackOO;
    const int oooRight = side_ == White ? WhiteOOO : BlackOOO;

    if ((castling_ & ooRight) && board_[base + 7] == rook && board_[base + 5] == NoPiece
        && board_[base + 6] == NoPiece && !isAttacked(e, them) && !isAttacked(base + 5, them)
        && !isAttacked(base + 6, them))
        out.push_back({e, base + 6, NoType});
    if ((castling_ & oooRight) && board_[base + 0] == rook && board_[base + 1] == NoPiece
        && board_[base + 2] == NoPiece && board_[base + 3] == NoPiece && !isAttacked(e, them)
        && !isAttacked(base + 3, them) && !isAttacked(base + 2, them))
        out.push_back({e, base + 2, NoType});
}

void Position::pseudoMoves(std::vector<Move> &out) const
{
    for (Square from = 0; from < 64; ++from) {
        Piece p = board_[from];
        if (p == NoPiece || colorOf(p) != side_)
            continue;
        const int f = fileOf(from), r = rankOf(from);

        auto step = [&](const Dir *dirs, int n) {
            for (int i = 0; i < n; ++i) {
                int nf = f + dirs[i].df, nr = r + dirs[i].dr;
                if (!onBoard(nf, nr))
                    continue;
                Piece t = board_[makeSquare(nf, nr)];
                if (t == NoPiece || colorOf(t) != side_)
                    out.push_back({from, makeSquare(nf, nr), NoType});
            }
        };
        auto slide = [&](const Dir *dirs) {
            for (int i = 0; i < 4; ++i) {
                int nf = f + dirs[i].df, nr = r + dirs[i].dr;
                while (onBoard(nf, nr)) {
                    Piece t = board_[makeSquare(nf, nr)];
                    if (t == NoPiece || colorOf(t) != side_)
                        out.push_back({from, makeSquare(nf, nr), NoType});
                    if (t != NoPiece)
                        break;
                    nf += dirs[i].df;
                    nr += dirs[i].dr;
                }
            }
        };

        switch (typeOf(p)) {
        case Pawn:   addPawnMoves(from, out); break;
        case Knight: step(KnightDirs, 8); break;
        case King:   step(KingDirs, 8); break;
        case Bishop: slide(BishopDirs); break;
        case Rook:   slide(RookDirs); break;
        case Queen:  slide(BishopDirs); slide(RookDirs); break;
        default: break;
        }
    }
    addCastling(out);
}

bool Position::leavesKingSafe(const Move &m) const
{
    Position next = after(m);
    Square k = next.kingSquare(side_);
    // A side without a king (possible only in anarchy games) cannot be in check.
    return k == NoSquare || !next.isAttacked(k, opposite(side_));
}

void Position::legalMoves(std::vector<Move> &out) const
{
    out.clear();
    std::vector<Move> pseudo;
    pseudo.reserve(64);
    pseudoMoves(pseudo);
    for (const Move &m : pseudo)
        if (leavesKingSafe(m))
            out.push_back(m);
}

std::vector<Move> Position::legalMoves() const
{
    std::vector<Move> out;
    out.reserve(64);
    legalMoves(out);
    return out;
}

bool Position::isLegal(const Move &m) const
{
    for (const Move &l : legalMoves())
        if (l == m)
            return true;
    return false;
}

bool Position::hasLegalMoves() const
{
    std::vector<Move> pseudo;
    pseudoMoves(pseudo);
    for (const Move &m : pseudo)
        if (leavesKingSafe(m))
            return true;
    return false;
}

bool Position::isCapture(const Move &m) const
{
    if (board_[m.to] != NoPiece)
        return true;
    return typeOf(board_[m.from]) == Pawn && m.to == ep_ && fileOf(m.from) != fileOf(m.to);
}

void Position::makeMove(const Move &m)
{
    const Piece p = board_[m.from];
    const PieceType type = typeOf(p);
    const bool capture = isCapture(m);

    if (type == Pawn && m.to == ep_ && board_[m.to] == NoPiece && fileOf(m.from) != fileOf(m.to))
        board_[makeSquare(fileOf(m.to), rankOf(m.from))] = NoPiece;  // the pawn taken en passant

    if (type == King && std::abs(fileOf(m.to) - fileOf(m.from)) == 2) {
        // Castling: the king's move is given, the rook follows.
        const int base = rankOf(m.from) * 8;
        const bool kingside = fileOf(m.to) == 6;
        Square rookFrom = base + (kingside ? 7 : 0), rookTo = base + (kingside ? 5 : 3);
        board_[rookTo] = board_[rookFrom];
        board_[rookFrom] = NoPiece;
    }

    board_[m.to] = m.promotion != NoType ? makePiece(side_, m.promotion) : p;
    board_[m.from] = NoPiece;

    castling_ &= rightsKeptAfterTouching(m.from) & rightsKeptAfterTouching(m.to);

    // Only record an en passant square when an enemy pawn stands next to the
    // landing square; this keeps FENs comparable with what engines print.
    ep_ = NoSquare;
    if (type == Pawn && std::abs(rankOf(m.to) - rankOf(m.from)) == 2) {
        const Piece enemyPawn = makePiece(opposite(side_), Pawn);
        const int f = fileOf(m.to), r = rankOf(m.to);
        if ((f > 0 && board_[makeSquare(f - 1, r)] == enemyPawn)
            || (f < 7 && board_[makeSquare(f + 1, r)] == enemyPawn))
            ep_ = (m.from + m.to) / 2;
    }

    halfmove_ = (type == Pawn || capture) ? 0 : halfmove_ + 1;
    if (side_ == Black)
        ++fullmove_;
    side_ = opposite(side_);
}

Position Position::after(const Move &m) const
{
    Position next = *this;
    next.makeMove(m);
    return next;
}

void Position::makeAnarchyMove(const Move &m)
{
    const Piece p = board_[m.from];
    const bool capture = board_[m.to] != NoPiece;
    Piece placed = p;
    if (typeOf(p) == Pawn && (rankOf(m.to) == 0 || rankOf(m.to) == 7)) {
        PieceType t = m.promotion;
        if (t != Knight && t != Bishop && t != Rook && t != Queen)
            t = Queen;
        placed = makePiece(colorOf(p), t);
    }
    board_[m.to] = placed;
    board_[m.from] = NoPiece;
    castling_ &= rightsKeptAfterTouching(m.from) & rightsKeptAfterTouching(m.to);
    ep_ = NoSquare;
    halfmove_ = (typeOf(p) == Pawn || capture) ? 0 : halfmove_ + 1;
    if (side_ == Black)
        ++fullmove_;
    side_ = opposite(side_);
}

bool Position::attacksFrom(Square from, Square target) const
{
    const Piece p = board_[from];
    if (p == NoPiece || from == target)
        return false;
    const int df = fileOf(target) - fileOf(from), dr = rankOf(target) - rankOf(from);
    const int adf = std::abs(df), adr = std::abs(dr);
    bool straight = false, diagonal = false;
    switch (typeOf(p)) {
    case Pawn:
        return adf == 1 && dr == (colorOf(p) == White ? 1 : -1);
    case Knight:
        return (adf == 1 && adr == 2) || (adf == 2 && adr == 1);
    case King:
        return std::max(adf, adr) == 1;
    case Bishop: diagonal = true; break;
    case Rook: straight = true; break;
    case Queen: straight = diagonal = true; break;
    default: return false;
    }
    if (!((straight && (df == 0 || dr == 0)) || (diagonal && adf == adr)))
        return false;
    // Every square between the two must be empty.
    const int sf = (df > 0) - (df < 0), sr = (dr > 0) - (dr < 0);
    for (int f = fileOf(from) + sf, r = rankOf(from) + sr; makeSquare(f, r) != target; f += sf, r += sr)
        if (board_[makeSquare(f, r)] != NoPiece)
            return false;
    return true;
}

Square Position::cheapestAttacker(Square target, Color by) const
{
    for (PieceType t : {Pawn, Knight, Bishop, Rook, Queen, King})
        for (Square s = 0; s < 64; ++s)
            if (board_[s] == makePiece(by, t) && attacksFrom(s, target))
                return s;
    return NoSquare;
}

std::string Position::problem() const
{
    for (Color c : {White, Black}) {
        const std::string name = c == White ? "White" : "Black";
        int kings = 0, pawns = 0, pieces = 0;
        for (Square s = 0; s < 64; ++s) {
            if (board_[s] == NoPiece || colorOf(board_[s]) != c)
                continue;
            ++pieces;
            kings += typeOf(board_[s]) == King;
            if (typeOf(board_[s]) == Pawn) {
                ++pawns;
                if (rankOf(s) == 0 || rankOf(s) == 7)
                    return name + " has a pawn on the first or last rank";
            }
        }
        if (kings != 1)
            return name + " has " + (kings == 0 ? std::string("no king") : std::to_string(kings) + " kings");
        if (pawns > 8 || pieces > 16)
            return name + " has too many pieces";
    }
    if (isAttacked(kingSquare(opposite(side_)), side_))
        return std::string(side_ == White ? "Black" : "White") + "'s king can be captured (the side not to move is in check)";
    return {};
}

bool Position::isInsufficientMaterial() const
{
    int minors = 0, knights = 0;
    int bishopSquareColors = 0;  // bit 0: a bishop on a dark square, bit 1: on a light square
    for (Square s = 0; s < 64; ++s) {
        switch (typeOf(board_[s])) {
        case Pawn: case Rook: case Queen:
            return false;
        case Knight:
            ++minors, ++knights;
            break;
        case Bishop:
            ++minors;
            bishopSquareColors |= ((fileOf(s) + rankOf(s)) % 2) ? 2 : 1;
            break;
        default:
            break;
        }
    }
    if (minors <= 1)
        return true;
    // Any number of bishops, all on the same square color, can never mate.
    return knights == 0 && bishopSquareColors != 3;
}

std::string Position::repetitionKey() const
{
    std::string f = fen();
    // Drop the en passant square and both clocks; re-add en passant only if usable.
    std::string key = f.substr(0, f.rfind(' ', f.rfind(' ', f.rfind(' ') - 1) - 1));
    if (ep_ != NoSquare) {
        for (const Move &m : legalMoves())
            if (m.to == ep_ && typeOf(board_[m.from]) == Pawn) {
                key += ' ' + squareName(ep_);
                break;
            }
    }
    return key;
}

} // namespace chess
