// Tests for the rules module: perft on the standard positions, plus SAN, FEN,
// game-end rules and PGN round trips.
//
//   verxgine_tests              run everything
//   verxgine_tests divide N FEN print per-move node counts (to hunt perft bugs)
#include "chess/game.h"
#include "chess/pgn.h"
#include "chess/san.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

using namespace chess;

namespace {

int failures = 0;

void check(bool ok, const std::string &what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what.c_str());
    if (!ok)
        ++failures;
}

std::uint64_t perft(const Position &pos, int depth)
{
    std::vector<Move> moves;
    pos.legalMoves(moves);
    if (depth == 1)
        return moves.size();
    std::uint64_t nodes = 0;
    for (const Move &m : moves)
        nodes += perft(pos.after(m), depth - 1);
    return nodes;
}

void perftTests()
{
    struct Case { const char *name, *fen; int depth; std::uint64_t expected; };
    // Expected counts from the Chess Programming Wiki "Perft Results" page.
    const Case cases[] = {
        {"startpos", Position::StartFen, 5, 4865609},
        {"Kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"Position 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"Position 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"Position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487},
        {"Position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
    };
    std::printf("Perft\n");
    for (const Case &c : cases) {
        Position pos;
        if (!pos.setFen(c.fen)) {
            check(false, std::string(c.name) + ": FEN rejected");
            continue;
        }
        auto t0 = std::chrono::steady_clock::now();
        std::uint64_t n = perft(pos, c.depth);
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        char buf[200];
        std::snprintf(buf, sizeof buf, "%-10s depth %d = %9llu (expected %9llu)  %.2fs", c.name, c.depth,
                      (unsigned long long)n, (unsigned long long)c.expected, secs);
        check(n == c.expected, buf);
    }
}

void fenTests()
{
    std::printf("FEN\n");
    const char *fens[] = {
        Position::StartFen,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3",
    };
    for (const char *f : fens) {
        Position p;
        check(p.setFen(f) && p.fen() == f, std::string("round trip ") + f);
    }
    Position p;
    check(!p.setFen("rnbqkbnr/pppppppp/9/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"), "rejects 9 empty squares");
    check(!p.setFen("rnbqkbnr/pppppppp/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"), "rejects 7 ranks");
    check(!p.setFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1"), "rejects bad side");
    check(p.fen() == Position::StartFen, "rejected FEN leaves position unchanged");

    // e2e4 with no black pawn next to e4: no en passant square is recorded.
    Position q = Position().after(Move::fromUci("e2e4"));
    check(q.fen() == "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1", "e4 has no ep square");
}

void sanTests()
{
    std::printf("SAN\n");
    struct Case { const char *fen, *uci, *san; };
    const Case cases[] = {
        {Position::StartFen, "g1f3", "Nf3"},
        {Position::StartFen, "e2e4", "e4"},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", "e1g1", "O-O"},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", "e1c1", "O-O-O"},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", "d5e6", "dxe6"},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", "f3f6", "Qxf6"},
        {"rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3", "e5f6", "exf6"},
        {"7k/P7/8/8/8/8/8/K7 w - - 0 1", "a7a8q", "a8=Q+"},
        {"7k/P7/8/8/8/8/8/K7 w - - 0 1", "a7a8n", "a8=N"},
        {"6k1/5ppp/8/8/8/8/8/K2R4 w - - 0 1", "d1d8", "Rd8#"},
        // Two knights can reach d2: disambiguate by file.
        {"4k3/8/8/8/8/8/8/1N2KN2 w - - 0 1", "b1d2", "Nbd2"},
        // Two rooks on the same file: disambiguate by rank.
        {"4k3/8/8/R7/8/8/8/R3K3 w - - 0 1", "a1a3", "R1a3"},
        // Three queens: needs the full square.
        {"4k3/8/8/8/8/Q1Q5/8/Q3K3 w - - 0 1", "a3b2", "Qa3b2"},
    };
    for (const Case &c : cases) {
        Position p;
        p.setFen(c.fen);
        Move m = Move::fromUci(c.uci);
        std::string san = toSan(p, m);
        check(san == c.san, std::string(c.uci) + " -> " + san + " (want " + c.san + ")");
        check(parseSan(p, c.san) == m, std::string("parse ") + c.san);
    }
    Position p;
    check(parseSan(p, "Ng1f3") == Move::fromUci("g1f3"), "parse over-disambiguated Ng1f3");
    check(parseSan(p, "e2e4") == Move::fromUci("e2e4"), "parse UCI e2e4");
    check(parseSan(p, "Nf6").isNull(), "reject impossible Nf6");
    check(parseSan(p, "e5").isNull(), "reject impossible e5");
}

Game playLine(const std::string &fen, const std::vector<std::string> &sans)
{
    Position start;
    start.setFen(fen);
    Game g(start);
    for (const std::string &s : sans)
        g.play(parseSan(g.position(), s));
    return g;
}

void gameEndTests()
{
    std::printf("Game end\n");
    Game mate = playLine(Position::StartFen, {"f3", "e5", "g4", "Qh4"});
    check(mate.result() == Result::BlackWins && mate.termination() == Termination::Checkmate, "fool's mate");

    Game stale = playLine("7k/8/6K1/8/8/8/8/5Q2 w - - 0 1", {"Qf7"});
    check(stale.result() == Result::Draw && stale.termination() == Termination::Stalemate, "stalemate");
    check(!stale.play(Move::fromUci("h8h7")), "no moves after game end");

    Game rep = playLine(Position::StartFen, {"Nf3", "Nf6", "Ng1", "Ng8", "Nf3", "Nf6", "Ng1"});
    check(!rep.isOver(), "two repetitions are not a draw");
    rep.play(parseSan(rep.position(), "Ng8"));
    check(rep.termination() == Termination::Threefold, "threefold repetition");

    Game fifty = playLine("4k3/8/8/8/8/8/8/R3K3 w - - 99 80", {"Ra2"});
    check(fifty.termination() == Termination::FiftyMoves, "fifty-move rule");
    Game fiftyMate = playLine("4k3/8/4K3/8/8/8/8/R7 w - - 99 80", {"Ra8"});
    check(fiftyMate.termination() == Termination::Checkmate, "mate beats the fifty-move rule");

    struct Mat { const char *fen; bool insufficient; };
    const Mat mats[] = {
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 1", true},
        {"4k3/8/8/8/8/8/8/2B1K3 w - - 0 1", true},
        {"4k3/8/8/8/8/8/8/1N2K3 w - - 0 1", true},
        {"4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1", true},   // bishops on the same color
        {"4k1b1/8/8/8/8/8/8/2B1K3 w - - 0 1", false}, // opposite colors
        {"4k3/8/8/8/8/8/8/1NN1K3 w - - 0 1", false},
        {"4k3/8/8/8/8/8/8/3PK3 w - - 0 1", false},
    };
    for (const Mat &m : mats) {
        Position p;
        p.setFen(m.fen);
        check(p.isInsufficientMaterial() == m.insufficient, std::string("insufficient material ") + m.fen);
    }

    // The en passant square only counts for repetition when the capture is possible.
    Position a, b;
    a.setFen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");
    b.setFen("4k3/8/8/8/3pP3/8/8/4K3 b - - 0 1");
    check(a.repetitionKey() != b.repetitionKey(), "usable ep square is part of the key");
    a.setFen("4k3/8/8/8/4P3/8/8/4K3 b - e3 0 1");
    b.setFen("4k3/8/8/8/4P3/8/8/4K3 b - - 0 1");
    check(a.repetitionKey() == b.repetitionKey(), "unusable ep square is ignored");
}

void pgnTests()
{
    std::printf("PGN\n");
    Game g = playLine(Position::StartFen, {"e4", "e5", "Nf3", "Nc6", "Bb5", "a6", "Bxc6", "dxc6", "O-O"});
    PgnGame pgn;
    pgn.game = g;
    pgn.setTag("White", "VerXhess");
    pgn.setTag("Black", "Stockfish");
    std::string text = writePgn(pgn);

    std::vector<PgnGame> games;
    std::string error;
    bool ok = readPgn(text, games, &error);
    check(ok && games.size() == 1, "round trip parses" + (error.empty() ? "" : ": " + error));
    if (ok && games.size() == 1) {
        check(games[0].game.position().fen() == g.position().fen(), "round trip reaches the same position");
        check(games[0].tag("White") == "VerXhess", "tags survive");
    }

    // Comments are written after their move and skipped when reading back.
    PgnGame commented;
    commented.game = playLine(Position::StartFen, {"e4", "e5", "Nf3"});
    commented.comments = {"+0.30/12 0.5s", "", "+0.25/14 1.0s"};
    std::string ctext = writePgn(commented);
    check(ctext.find("1. e4 {+0.30/12 0.5s} e5 2. Nf3 {+0.25/14 1.0s} *") != std::string::npos,
          "move comments in movetext");
    games.clear();
    check(readPgn(ctext, games) && games.size() == 1 && games[0].game.plyCount() == 3,
          "commented PGN reads back");

    const char *messy =
        "[Event \"Test\"]\n[SetUp \"1\"]\n[FEN \"4k3/8/8/8/8/8/8/R3K3 b - - 0 1\"]\n\n"
        "1... Kd7 {a comment} 2. Ra7+ (2. Kd2 Ke6 (2... Kc6)) Kc6 $1 3. Ke2! ; line comment\n"
        "3... Kb6?! 4. Ra1 1/2-1/2\n\n"
        "[Event \"Second\"]\n\n1.e4 e5 2.Qh5 Nc6 3.Bc4 Nf6 4.Qxf7# 1-0\n";
    games.clear();
    ok = readPgn(messy, games, &error);
    check(ok && games.size() == 2, "reads two games with comments, variations, NAGs" + (ok ? "" : ": " + error));
    if (games.size() == 2) {
        check(games[0].game.plyCount() == 6, "first game has 6 plies");
        check(games[0].game.result() == Result::Draw, "first game result from the result token");
        check(games[1].game.termination() == Termination::Checkmate, "second game ends in mate");
    }
    games.clear();
    ok = readPgn("1. e4 e5 2. Ke3 *", games, &error);
    check(!ok, "rejects an illegal move: " + error);
}

void anarchyTests()
{
    std::printf("Anarchy\n");
    struct Case { const char *fen, *uci, *san, *after; };
    const Case cases[] = {
        // A knight flying across the board, capturing.
        {Position::StartFen, "b1h7", "Nb1xh7", "rnbqkbnr/pppppppN/8/8/8/8/PPPPPPPP/R1BQKBNR b KQkq - 0 1"},
        // A pawn teleporting forward three squares.
        {Position::StartFen, "e2e5", "e2-e5", "rnbqkbnr/pppppppp/8/4P3/8/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1"},
        // A pawn landing on the last rank becomes a queen (and gives check here).
        {"4k3/8/8/8/8/8/P7/4K3 w - - 0 1", "a2a8", "a2-a8=Q+", "Q3k3/8/8/8/8/8/8/4K3 b - - 0 1"},
        // A black pawn reaching the first rank, too.
        {"4k3/7p/8/8/8/8/8/4K3 b - - 0 1", "h7h1", "h7-h1=Q+", "4k3/8/8/8/8/8/8/4K2q w - - 0 2"},
        // Capturing one's own piece; the rook teleport also kills the castling rights it touches.
        {Position::StartFen, "e1e2", "Ke1xe2", "rnbqkbnr/pppppppp/8/8/8/8/PPPPKPPP/RNBQ1BNR b kq - 0 1"},
        {Position::StartFen, "h1h5", "Rh1-h5", "rnbqkbnr/pppppppp/8/7R/8/8/PPPPPPPP/RNBQKBN1 b Qkq - 1 1"},
    };
    for (const Case &c : cases) {
        Position p;
        p.setFen(c.fen);
        Move m = Move::fromUci(c.uci);
        std::string san = anarchySan(p, m);
        p.makeAnarchyMove(m);
        check(san == c.san && p.fen() == c.after,
              std::string(c.uci) + " -> " + san + "  " + p.fen());
    }

    // Capturing one's own king leaves that side without one.
    Position p;
    p.setFen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1");
    p.makeAnarchyMove(Move::fromUci("d1e1"));
    check(p.kingSquare(White) == NoSquare && p.kingSquare(Black) == 60, "own king captured: White has none");

    // The referee's attacker: cheapest first, and blocked lines do not count.
    p.setFen("4k3/3P4/8/8/8/8/8/4R1K1 b - - 0 1");
    check(p.cheapestAttacker(60, White) == parseSquare("d7"), "pawn is the cheapest attacker of e8");
    p.setFen("4k3/8/8/8/8/8/4N3/4R1K1 b - - 0 1");
    check(p.cheapestAttacker(60, White) == NoSquare, "rook behind its own knight does not attack");
    p.setFen("4k3/8/8/8/8/8/8/Q3R1K1 b - - 0 1");
    check(p.cheapestAttacker(60, White) == parseSquare("e1"), "rook before queen");
    p.setFen("3Qk3/8/8/8/8/8/8/6K1 b - - 0 1");
    check(p.cheapestAttacker(60, White) == parseSquare("d8"), "adjacent queen attacks");
}

void loadTests()
{
    std::printf("Loading\n");
    // An anarchy game as VerXgine writes it: illegal moves, the referee's capture.
    Game g;
    auto force = [&](const char *uci) {
        const Position &pos = g.position();
        Move m = Move::fromUci(uci);
        Position next = pos;
        next.makeAnarchyMove(m);
        g.playForced(m, anarchySan(pos, m), false, next);
    };
    force("b1h7");
    g.play(parseSan(g.position(), "e5"));
    g.play(parseSan(g.position(), "Nxf8"));
    g.play(parseSan(g.position(), "Qh4"));
    force("f2f3");
    {
        // The referee's capture, forced like the controller does.
        const Position &pos = g.position();
        Move m = Move::fromUci("h4e1");
        Position next = pos;
        next.makeAnarchyMove(m);
        g.playForced(m, "Qxe1", true, next);
    }
    g.setResult(Result::BlackWins, Termination::KingCaptured);
    PgnGame out;
    out.game = g;
    out.setTag("White", "Human");
    out.setTag("Variant", "VerXgine anarchy");
    out.comments = {"", "+0.20/12 0.50s", "", "", "", "referee captures the hanging king"};
    const std::string text = writePgn(out);

    std::vector<PgnGame> in;
    std::string error;
    const bool ok = readPgn(text + text, in, &error);
    check(ok && in.size() == 2, "anarchy PGN reads back (twice in one file) " + error);
    if (!ok || in.empty())
        return;
    const Game &r = in[0].game;
    check(r.plyCount() == 6 && r.position().fen() == g.position().fen(), "same final position: " + r.position().fen());
    check(!r.moves()[0].legal && r.moves()[1].legal && !r.moves()[4].legal, "illegal moves stay marked");
    check(r.result() == Result::BlackWins && r.termination() == Termination::KingCaptured, "result and termination restored");
    check(in[0].comments.size() >= 6 && in[0].comments[1] == "+0.20/12 0.50s"
              && in[0].comments[5] == "referee captures the hanging king",
          "comments kept, our illegal-move notes dropped");
    check(writePgn(in[0]) == text, "writing it again gives the same text");

    // Positions normal chess cannot have.
    struct Case { const char *fen, *problem; };
    const Case cases[] = {
        {Position::StartFen, ""},
        {"8/8/8/8/8/8/8/4K3 w - - 0 1", "Black has no king"},
        {"k3k3/8/8/8/8/8/8/4K3 w - - 0 1", "Black has 2 kings"},
        {"4k3/8/8/8/8/8/8/P3K3 w - - 0 1", "White has a pawn on the first or last rank"},
        {"4k3/4Q3/8/8/8/8/8/4K3 w - - 0 1", "Black's king can be captured (the side not to move is in check)"},
    };
    for (const Case &c : cases) {
        Position p;
        p.setFen(c.fen);
        check(p.problem() == c.problem, std::string(c.fen) + " -> \"" + p.problem() + "\"");
    }
}

void divide(int depth, const std::string &fen)
{
    Position pos;
    if (!pos.setFen(fen)) {
        std::printf("bad FEN\n");
        return;
    }
    std::uint64_t total = 0;
    for (const Move &m : pos.legalMoves()) {
        std::uint64_t n = depth > 1 ? perft(pos.after(m), depth - 1) : 1;
        std::printf("%s: %llu\n", m.uci().c_str(), (unsigned long long)n);
        total += n;
    }
    std::printf("\nNodes searched: %llu\n", (unsigned long long)total);
}

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 3 && std::string(argv[1]) == "divide") {
        divide(std::atoi(argv[2]), argc >= 4 ? argv[3] : Position::StartFen);
        return 0;
    }
    fenTests();
    sanTests();
    gameEndTests();
    pgnTests();
    anarchyTests();
    loadTests();
    perftTests();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
