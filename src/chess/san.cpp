#include "chess/san.h"

#include <cstdlib>

namespace chess {

namespace {

// Removes everything that SAN writers disagree on, so "exd5+", "ed5" style
// variants aside, two spellings of the same move compare equal.
std::string normalize(std::string s)
{
    std::string out;
    for (char c : s) {
        if (c == '+' || c == '#' || c == '!' || c == '?' || c == 'x' || c == ':' || c == '=')
            continue;
        out += c == '0' ? 'O' : c;  // "0-0" -> "O-O"
    }
    // Promotion pieces are sometimes written in lowercase ("e8q").
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'h' && out.size() >= 3) {
        char &last = out.back();
        if (last == 'q' || last == 'r' || last == 'b' || last == 'n')
            last = char(last - 'a' + 'A');
    }
    return out;
}

} // namespace

std::string toSan(const Position &pos, const Move &m)
{
    const Piece p = pos.at(m.from);
    const PieceType type = typeOf(p);
    std::string san;

    if (type == King && std::abs(fileOf(m.to) - fileOf(m.from)) == 2) {
        san = fileOf(m.to) == 6 ? "O-O" : "O-O-O";
    } else if (type == Pawn) {
        if (pos.isCapture(m))
            san = std::string(1, char('a' + fileOf(m.from))) + 'x';
        san += squareName(m.to);
        if (m.promotion != NoType)
            san += std::string("=") + "?PNBRQK"[m.promotion];
    } else {
        san = "?PNBRQK"[type];
        // Disambiguate only as much as needed: file first, then rank, then both.
        bool ambiguous = false, sameFile = false, sameRank = false;
        for (const Move &o : pos.legalMoves()) {
            if (o.to != m.to || o.from == m.from || pos.at(o.from) != p)
                continue;
            ambiguous = true;
            sameFile |= fileOf(o.from) == fileOf(m.from);
            sameRank |= rankOf(o.from) == rankOf(m.from);
        }
        if (ambiguous) {
            if (!sameFile)
                san += char('a' + fileOf(m.from));
            else if (!sameRank)
                san += char('1' + rankOf(m.from));
            else
                san += squareName(m.from);
        }
        if (pos.isCapture(m))
            san += 'x';
        san += squareName(m.to);
    }

    Position next = pos.after(m);
    if (next.inCheck())
        san += next.hasLegalMoves() ? "+" : "#";
    return san;
}

std::string anarchySan(const Position &pos, const Move &m)
{
    const Piece p = pos.at(m.from);
    std::string san;
    if (typeOf(p) != Pawn)
        san += "?PNBRQK"[typeOf(p)];
    san += squareName(m.from);
    san += pos.at(m.to) != NoPiece ? 'x' : '-';
    san += squareName(m.to);
    Position next = pos;
    next.makeAnarchyMove(m);
    if (typeOf(p) == Pawn && typeOf(next.at(m.to)) != Pawn)
        san += std::string("=") + "?PNBRQK"[typeOf(next.at(m.to))];
    if (next.inCheck())
        san += '+';
    return san;
}

Move parseSan(const Position &pos, const std::string &san)
{
    const std::string wanted = normalize(san);
    if (wanted.empty())
        return {};
    const std::vector<Move> moves = pos.legalMoves();
    for (const Move &m : moves)
        if (normalize(toSan(pos, m)) == wanted)
            return m;

    // Over-disambiguated SAN ("Ngf3" when only one knight can go) is still unambiguous.
    if (wanted.size() >= 4 && std::string("NBRQK").find(wanted[0]) != std::string::npos) {
        Square to = parseSquare(wanted.substr(wanted.size() - 2));
        std::string hint = wanted.substr(1, wanted.size() - 3);
        Move found;
        for (const Move &m : moves) {
            if (m.to != to || pieceToChar(pos.at(m.from)) != (pos.sideToMove() == White ? wanted[0] : char(wanted[0] + 32)))
                continue;
            std::string from = squareName(m.from);
            bool ok = true;
            for (char c : hint)
                ok &= from.find(c) != std::string::npos;
            if (ok) {
                if (!found.isNull())
                    return {};  // still ambiguous
                found = m;
            }
        }
        if (!found.isNull())
            return found;
    }

    Move uci = Move::fromUci(san);
    if (!uci.isNull())
        for (const Move &m : moves)
            if (m == uci)
                return m;
    return {};
}

} // namespace chess
