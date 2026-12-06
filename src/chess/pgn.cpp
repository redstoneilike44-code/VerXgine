#include "chess/pgn.h"
#include "chess/san.h"

#include <cctype>

namespace chess {

std::string PgnGame::tag(const std::string &name) const
{
    for (const auto &t : tags)
        if (t.first == name)
            return t.second;
    return {};
}

void PgnGame::setTag(const std::string &name, const std::string &value)
{
    for (auto &t : tags)
        if (t.first == name) {
            t.second = value;
            return;
        }
    tags.emplace_back(name, value);
}

namespace {

std::string escape(const std::string &s)
{
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c;
    }
    return out;
}

} // namespace

std::string writePgn(const PgnGame &pgn)
{
    static const char *roster[] = {"Event", "Site", "Date", "Round", "White", "Black", "Result"};
    const Game &g = pgn.game;
    const std::string result = resultString(g.result());
    const std::string startFen = g.startPosition().fen();
    const bool customStart = startFen != Position::StartFen;

    std::string out;
    auto writeTag = [&](const std::string &name, const std::string &value) {
        out += '[' + name + " \"" + escape(value) + "\"]\n";
    };
    for (const char *name : roster) {
        std::string v = name == std::string("Result") ? result : pgn.tag(name);
        writeTag(name, v.empty() ? "?" : v);
    }
    if (customStart) {
        writeTag("SetUp", "1");
        writeTag("FEN", startFen);
    }
    for (const auto &t : pgn.tags) {
        bool skip = t.first == "SetUp" || t.first == "FEN" || t.first == "Termination";
        for (const char *name : roster)
            skip |= t.first == name;
        if (!skip)
            writeTag(t.first, t.second);
    }
    if (g.termination() != Termination::None)
        writeTag("Termination", terminationText(g.termination()));
    out += '\n';

    // Movetext, wrapped below 80 columns as the PGN standard asks.
    std::string line;
    auto emit = [&](const std::string &token) {
        if (!line.empty() && line.size() + 1 + token.size() > 79) {
            out += line + '\n';
            line.clear();
        }
        if (!line.empty())
            line += ' ';
        line += token;
    };
    int moveNo = g.startPosition().fullmoveNumber();
    Color side = g.startPosition().sideToMove();
    for (int i = 0; i < g.plyCount(); ++i) {
        if (side == White)
            emit(std::to_string(moveNo) + '.');
        else if (i == 0)
            emit(std::to_string(moveNo) + "...");
        const PlayedMove &pm = g.moves()[i];
        emit(pm.san);
        if (i < int(pgn.comments.size()) && !pgn.comments[i].empty()) {
            std::string c = pgn.comments[i];
            for (char &ch : c)
                if (ch == '}')
                    ch = ')';  // a "}" would end the comment early
            emit("{" + c + "}");
        }
        // Anarchy moves cannot be replayed by other programs; leave a note and the position.
        if (!pm.legal)
            emit("{illegal move " + pm.move.uci() + ", position after: " + g.positionAt(i + 1).fen() + "}");
        if (side == Black)
            ++moveNo;
        side = opposite(side);
    }
    emit(result);
    out += line + "\n\n";
    return out;
}

namespace {

// Splits PGN text into tag pairs and movetext tokens, game by game.
class PgnReader {
public:
    explicit PgnReader(const std::string &text) : s_(text) {}

    bool atEnd()
    {
        skipSpace();
        return i_ >= s_.size();
    }

    bool readGame(PgnGame &game, std::string *error)
    {
        game = PgnGame();
        // Tag section.
        while (!atEnd() && s_[i_] == '[') {
            ++i_;
            std::string name, value;
            while (i_ < s_.size() && !std::isspace(uchar(s_[i_])) && s_[i_] != '"' && s_[i_] != ']')
                name += s_[i_++];
            skipSpace();
            if (i_ < s_.size() && s_[i_] == '"') {
                ++i_;
                while (i_ < s_.size() && s_[i_] != '"') {
                    if (s_[i_] == '\\' && i_ + 1 < s_.size())
                        ++i_;
                    value += s_[i_++];
                }
                ++i_;
            }
            while (i_ < s_.size() && s_[i_] != ']' && s_[i_] != '\n')
                ++i_;
            if (i_ < s_.size() && s_[i_] == ']')
                ++i_;
            game.tags.emplace_back(name, value);
        }

        Position start;
        std::string fen = game.tag("FEN");
        if (!fen.empty() && !start.setFen(fen)) {
            if (error)
                *error = "invalid FEN tag: " + fen;
            return false;
        }
        game.game.reset(start);

        // Movetext, until a result token or the next tag section.
        while (!atEnd()) {
            char c = s_[i_];
            if (c == '[')
                break;
            if (c == '{') {
                skipPast('}');
                continue;
            }
            if (c == ';') {
                skipPast('\n');
                continue;
            }
            if (c == '(') {
                skipVariation();
                continue;
            }
            std::string tok = readToken();
            if (tok.empty()) {
                ++i_;
                continue;
            }
            if (tok[0] == '$')
                continue;  // NAG
            if (tok == "1-0" || tok == "0-1" || tok == "1/2-1/2" || tok == "*") {
                if (tok != "*" && !game.game.isOver())
                    game.game.setResult(parseResult(tok), Termination::None);
                break;
            }
            // Strip a leading move number ("12." or "12...") glued to the move.
            size_t k = 0;
            while (k < tok.size() && std::isdigit(uchar(tok[k])))
                ++k;
            if (k > 0 && k < tok.size() && tok[k] == '.') {
                while (k < tok.size() && tok[k] == '.')
                    ++k;
                tok = tok.substr(k);
            } else if (k == tok.size()) {
                continue;  // a bare number
            }
            if (tok.empty())
                continue;
            Move m = parseSan(game.game.position(), tok);
            if (m.isNull() || !game.game.play(m)) {
                if (error)
                    *error = "illegal or unknown move \"" + tok + "\" at ply "
                             + std::to_string(game.game.plyCount() + 1);
                return false;
            }
        }
        return true;
    }

private:
    using uchar = unsigned char;

    void skipSpace()
    {
        while (i_ < s_.size()) {
            if (std::isspace(uchar(s_[i_])))
                ++i_;
            else if (s_[i_] == '%' && (i_ == 0 || s_[i_ - 1] == '\n'))
                skipPast('\n');  // escape line
            else
                break;
        }
    }
    void skipPast(char end)
    {
        while (i_ < s_.size() && s_[i_] != end)
            ++i_;
        ++i_;
    }
    void skipVariation()
    {
        int depth = 0;
        while (i_ < s_.size()) {
            char c = s_[i_++];
            if (c == '{')
                skipPast('}');
            else if (c == '(')
                ++depth;
            else if (c == ')' && --depth == 0)
                return;
        }
    }
    std::string readToken()
    {
        std::string tok;
        while (i_ < s_.size()) {
            char c = s_[i_];
            if (std::isspace(uchar(c)) || c == '{' || c == '(' || c == ')' || c == ';' || c == '[')
                break;
            tok += c;
            ++i_;
        }
        return tok;
    }

    const std::string &s_;
    size_t i_ = 0;
};

} // namespace

bool readPgn(const std::string &text, std::vector<PgnGame> &out, std::string *error)
{
    PgnReader reader(text);
    while (!reader.atEnd()) {
        PgnGame g;
        if (!reader.readGame(g, error))
            return false;
        out.push_back(std::move(g));
    }
    return true;
}

} // namespace chess
