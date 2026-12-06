#include "chess/game.h"
#include "chess/san.h"

namespace chess {

std::string resultString(Result r)
{
    switch (r) {
    case Result::WhiteWins: return "1-0";
    case Result::BlackWins: return "0-1";
    case Result::Draw:      return "1/2-1/2";
    default:                return "*";
    }
}

Result parseResult(const std::string &s)
{
    if (s == "1-0") return Result::WhiteWins;
    if (s == "0-1") return Result::BlackWins;
    if (s == "1/2-1/2") return Result::Draw;
    return Result::Unfinished;
}

std::string terminationText(Termination t)
{
    switch (t) {
    case Termination::Checkmate:            return "checkmate";
    case Termination::Stalemate:            return "stalemate";
    case Termination::FiftyMoves:           return "fifty-move rule";
    case Termination::Threefold:            return "threefold repetition";
    case Termination::InsufficientMaterial: return "insufficient material";
    case Termination::Timeout:              return "time forfeit";
    case Termination::Resignation:          return "resignation";
    case Termination::IllegalMove:          return "illegal move";
    case Termination::KingCaptured:         return "king captured";
    case Termination::NoKing:               return "no king left";
    case Termination::EngineError:          return "engine error";
    case Termination::Adjourned:            return "adjourned";
    default:                                return "";
    }
}

Game::Game(const Position &start)
{
    reset(start);
}

void Game::reset(const Position &start)
{
    positions_.assign(1, start);
    keys_.assign(1, start.repetitionKey());
    moves_.clear();
    result_ = Result::Unfinished;
    termination_ = Termination::None;
    updateStatus();
}

bool Game::play(const Move &m)
{
    if (isOver() || !position().isLegal(m))
        return false;
    std::string san = toSan(position(), m);
    Position next = position().after(m);
    playForced(m, san, true, next);
    return true;
}

void Game::playForced(const Move &m, const std::string &san, bool legal, const Position &after)
{
    moves_.push_back({m, san, legal});
    positions_.push_back(after);
    keys_.push_back(after.repetitionKey());
    updateStatus();
}

void Game::truncate(int ply)
{
    if (ply < 0 || ply >= int(positions_.size()))
        return;
    positions_.resize(ply + 1);
    keys_.resize(ply + 1);
    moves_.resize(ply);
    result_ = Result::Unfinished;
    termination_ = Termination::None;
    updateStatus();
}

void Game::setResult(Result r, Termination t)
{
    result_ = r;
    termination_ = t;
}

void Game::updateStatus()
{
    const Position &pos = position();
    if (!pos.hasLegalMoves()) {
        if (pos.inCheck())
            setResult(pos.sideToMove() == White ? Result::BlackWins : Result::WhiteWins,
                      Termination::Checkmate);
        else
            setResult(Result::Draw, Termination::Stalemate);
        return;
    }
    if (pos.isInsufficientMaterial()) {
        setResult(Result::Draw, Termination::InsufficientMaterial);
        return;
    }
    // A GUI arbiter applies the draw rules automatically instead of waiting for a claim.
    if (pos.halfmoveClock() >= 100) {
        setResult(Result::Draw, Termination::FiftyMoves);
        return;
    }
    int repeats = 0;
    for (const std::string &k : keys_)
        repeats += k == keys_.back();
    if (repeats >= 3)
        setResult(Result::Draw, Termination::Threefold);
}

} // namespace chess
