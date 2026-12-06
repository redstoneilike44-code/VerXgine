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

    std::string tag(const std::string &name) const;
    void setTag(const std::string &name, const std::string &value);
};

// Writes one game. The Seven Tag Roster comes first; FEN/SetUp tags are added
// automatically for games that do not start from the standard position.
std::string writePgn(const PgnGame &pgn);

// Reads every game in the text. Comments, variations and NAGs are skipped.
// On a bad move, stops and returns false with a message; games read so far stay in `out`.
bool readPgn(const std::string &text, std::vector<PgnGame> &out, std::string *error = nullptr);

} // namespace chess
