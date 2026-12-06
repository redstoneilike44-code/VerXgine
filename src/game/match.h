// A match: N games between two engines. Colors alternate every game; with an
// opening file each opening is played twice, once with each engine as White.
// Pure bookkeeping: whoever runs the games asks nextGame() and record()s results.
#pragma once

#include "chess/game.h"
#include "game/gamecontroller.h"

#include <QString>

#include <array>
#include <vector>

struct MatchSetup {
    std::array<EngineConfig, 2> engines;  // A, B
    int games = 10;
    TimeControl timeControl = TimeControl::moveTime(1000);
    std::vector<chess::Position> openings;  // empty: the standard start position
    QString openingsFile;                   // for display only
    bool anarchy = false;
};

// Elo difference estimated from a score, with a 95 % margin and the
// likelihood of superiority (LOS: the chance that A is really stronger).
struct EloEstimate {
    bool valid = false;  // false with no games, or all won / all lost (no finite estimate)
    double elo = 0;
    double margin = 0;
    double los = 0.5;
    static EloEstimate fromScore(int wins, int draws, int losses);
    QString text() const;  // "+108 ± 160", or "—"
};

class Match {
public:
    explicit Match(const MatchSetup &setup);

    // Reads an EPD (or FEN) file: one position per line; fields after the first
    // four (EPD opcodes like "bm", or move counters) are ignored. Lines that are
    // empty, start with '#', or are not legal chess positions are skipped
    // (counted in `skipped`). False with `error` if the file cannot be read or has no positions.
    static bool readOpenings(const QString &path, std::vector<chess::Position> &out, QString *error,
                             int *skipped = nullptr);

    const MatchSetup &setup() const { return setup_; }
    // Names for display: the same engine on both sides becomes "X" and "X (2)".
    QString name(int engine) const;

    int played() const { return int(records_.size()); }
    bool isFinished() const { return played() >= setup_.games; }

    // Game number `game` (0-based): which engine is White (0 = A), and the opening.
    int whiteOf(int game) const { return game % 2; }
    int openingOf(int game) const;  // -1 = standard start position
    // The setup of the next game, ready for GameController::newGame.
    GameSetup nextGame() const;

    struct Record {
        int white = 0;  // 0 = A
        int opening = -1;
        chess::Result result = chess::Result::Unfinished;
        chess::Termination termination = chess::Termination::None;
        int plies = 0;
    };
    // Records the result of the game nextGame() set up. Unfinished results are not counted.
    bool record(chess::Result result, chess::Termination termination, int plies);
    const std::vector<Record> &records() const { return records_; }

    // From A's point of view.
    int wins() const;
    int draws() const;
    int losses() const;
    double points() const { return wins() + draws() * 0.5; }
    EloEstimate elo() const { return EloEstimate::fromScore(wins(), draws(), losses()); }

    // Score of one record for A: 1, 0.5 or 0.
    static double scoreForA(const Record &r);

private:
    MatchSetup setup_;
    std::vector<Record> records_;
};
