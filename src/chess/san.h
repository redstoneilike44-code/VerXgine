// Standard Algebraic Notation (SAN): "Nf3", "exd5", "O-O", "e8=Q+".
#pragma once

#include "chess/position.h"

#include <string>

namespace chess {

// SAN of a legal move in pos, including the check (+) or mate (#) suffix.
std::string toSan(const Position &pos, const Move &m);

// Parses SAN (lenient about x, =, +, #, !, ? and "0-0"). Also accepts UCI
// notation ("e2e4"). Returns a null Move if no legal move matches.
Move parseSan(const Position &pos, const std::string &san);

} // namespace chess
