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
                ++i_;
                std::string comment;
                for (; i_ < s_.size() && s_[i_] != '}'; ++i_)
                    comment += s_[i_] == '\n' ? ' ' : s_[i_];
                ++i_;
                addComment(game, comment);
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
                const Result r = parseResult(tok);
                if (r != Result::Unfinished && (!game.game.isOver() || game.game.result() != r))
                    game.game.setResult(r, Termination::None);
                const Termination t = terminationFromText(game.tag("Termination"));
                if (t != Termination::None && (r != Result::Unfinished || t == Termination::Adjourned))
                    game.game.setResult(r, t);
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
            const Position &pos = game.game.position();
            Move m = parseSan(pos, tok);
            if (!m.isNull() && !game.game.isOver()) {
                game.game.play(m);
                continue;
            }
            // Anarchy games: a move the rules forbid, or any move after the rules
            // already ended the game (the referee's king capture).
            if (m.isNull())
                m = parseAnarchyMove(pos, tok);
            if (!m.isNull()) {
                const bool legal = pos.isLegal(m);
                Position next = pos;
                if (legal)
                    next.makeMove(m);
                else
                    next.makeAnarchyMove(m);
                game.game.playForced(m, legal ? toSan(pos, m) : anarchySan(pos, m), legal, next);
                continue;
            }
            {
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

    static Termination terminationFromText(const std::string &text)
    {
        for (int t = int(Termination::None) + 1; t <= int(Termination::Adjourned); ++t)
            if (terminationText(Termination(t)) == text)
                return Termination(t);
        return Termination::None;
    }

    static void addComment(PgnGame &game, std::string comment)
    {
        while (!comment.empty() && std::isspace(uchar(comment.back())))
            comment.pop_back();
        while (!comment.empty() && std::isspace(uchar(comment.front())))
            comment.erase(0, 1);
        const int ply = game.game.plyCount();
        if (ply == 0 || comment.empty() || comment.rfind("illegal move ", 0) == 0)
            return;  // our own anarchy note: writePgn writes it again
        game.comments.resize(ply);
        std::string &c = game.comments[ply - 1];
        c += (c.empty() ? "" : " ") + comment;
    }

    // "Nb1xh7", "e2-e8=Q+", "Ke1-e3" (anarchySan), or a short capture of the
    // enemy king ("Qxe1"), which only the anarchy referee plays.
    static Move parseAnarchyMove(const Position &pos, std::string tok)
    {
        while (!tok.empty() && std::string("+#!?").find(tok.back()) != std::string::npos)
            tok.pop_back();
        PieceType promo = NoType;
        if (tok.size() > 2 && tok[tok.size() - 2] == '=') {
            promo = typeOf(charToPiece(char(std::tolower(uchar(tok.back())))));
            tok.resize(tok.size() - 2);
        }
        PieceType type = Pawn;
        if (!tok.empty() && std::string("NBRQK").find(tok[0]) != std::string::npos) {
            type = typeOf(charToPiece(char(std::tolower(uchar(tok[0])))));
            tok.erase(0, 1);
        }
        const Color us = pos.sideToMove();
        // Long form: from square, '-' or 'x', to square.
        if (tok.size() == 5 && (tok[2] == '-' || tok[2] == 'x')) {
            Square from = parseSquare(tok.substr(0, 2)), to = parseSquare(tok.substr(3, 2));
            if (from == NoSquare || to == NoSquare || from == to || pos.at(from) != makePiece(us, type))
                return {};
            return Move{from, to, promo};
        }
        // Short capture of the king: [file|rank]x<king square>.
        if (tok.size() < 3 || tok[tok.size() - 3] != 'x')
            return {};
        const Square to = parseSquare(tok.substr(tok.size() - 2));
        if (to == NoSquare || pos.at(to) != makePiece(opposite(us), King))
            return {};
        const std::string hint = tok.substr(0, tok.size() - 3);
        for (Square s = 0; s < 64; ++s) {
            if (pos.at(s) != makePiece(us, type) || !pos.attacksFrom(s, to))
                continue;
            const std::string name = squareName(s);
            bool ok = true;
            for (char h : hint)
                ok &= name.find(h) != std::string::npos;
            if (ok)
                return Move{s, to, NoType};
        }
        return {};
    }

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
