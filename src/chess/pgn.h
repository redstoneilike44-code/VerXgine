// PGN export and import.
#pragma once

#include "chess/game.h"

#include <string>
#include <utility>
#include <vector>

namespace chess {

struct PgnGame {
    std::vector<std::pair<std::string, std::string>> tags;  // in file order
    Game game;
    // Optional comment after each move (index = ply - 1), e.g. "+0.35/16 1.2s".
    // readPgn fills it too (several comments after one move are joined with a space);
    // VerXgine's own "illegal move ..." notes are left out, writePgn adds them again.
    std::vector<std::string> comments;

    std::string tag(const std::string &name) const;
    void setTag(const std::string &name, const std::string &value);
};

// Writes one game. The Seven Tag Roster comes first; FEN/SetUp tags are added
// automatically for games that do not start from the standard position.
std::string writePgn(const PgnGame &pgn);

// Reads every game in the text. Variations and NAGs are skipped. Moves the rules
// forbid are accepted in VerXgine's anarchy notation ("Nb1xh7", "e2-e8=Q") and as
// king captures, so anarchy games load back; a [Termination] tag VerXgine wrote is
// restored too.
// On a bad move, stops and returns false with a message; games read so far stay in `out`.
bool readPgn(const std::string &text, std::vector<PgnGame> &out, std::string *error = nullptr);

} // namespace chess
