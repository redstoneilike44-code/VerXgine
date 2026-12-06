#include "game/match.h"

#include <QFile>
#include <QStringList>
#include <QTextStream>

#include <cmath>

using namespace chess;

EloEstimate EloEstimate::fromScore(int wins, int draws, int losses)
{
    EloEstimate e;
    const int n = wins + draws + losses;
    if (n == 0)
        return e;
    if (wins + losses > 0)
        e.los = 0.5 * (1 + std::erf((wins - losses) / std::sqrt(2.0 * (wins + losses))));
    const double s = (wins + draws * 0.5) / n;
    if (s <= 0 || s >= 1)
        return e;  // all won or all lost: the estimate would be infinite
    auto elo = [](double x) { return -400 * std::log10(1 / x - 1); };
    // Per-game variance of the score, then the standard error of the mean.
    const double var = (wins * std::pow(1 - s, 2) + draws * std::pow(0.5 - s, 2) + losses * std::pow(s, 2)) / n;
    const double se = std::sqrt(var / n);
    const double lo = std::max(s - 1.96 * se, 1e-6), hi = std::min(s + 1.96 * se, 1 - 1e-6);
    e.valid = true;
    e.elo = elo(s);
    e.margin = (elo(hi) - elo(lo)) / 2;
    return e;
}

QString EloEstimate::text() const
{
    if (!valid)
        return QStringLiteral("—");
    // Halves away from zero (-58.5 -> -59), as people round.
    return QStringLiteral("%1%2 ± %3").arg(elo >= 0 ? "+" : "").arg(std::lround(elo)).arg(std::lround(margin));
}

Match::Match(const MatchSetup &setup) : setup_(setup) {}

bool Match::readOpenings(const QString &path, std::vector<Position> &out, QString *error, int *skipped)
{
    out.clear();
    if (skipped)
        *skipped = 0;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = "cannot read " + path + ": " + f.errorString();
        return false;
    }
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QStringList fields = line.split(QChar(' '), Qt::SkipEmptyParts);
        Position p;
        const bool ok = fields.size() >= 4 && p.setFen((fields.mid(0, 4).join(' ') + " 0 1").toStdString())
                        && p.problem().empty() && p.hasLegalMoves();
        if (ok)
            out.push_back(p);
        else if (skipped)
            ++*skipped;
    }
    if (out.empty()) {
        if (error)
            *error = path + " has no usable positions";
        return false;
    }
    return true;
}

QString Match::name(int engine) const
{
    const QString n = setup_.engines[engine].name;
    if (engine == 1 && n == setup_.engines[0].name)
        return n + " (2)";
    return n;
}

int Match::openingOf(int game) const
{
    if (setup_.openings.empty())
        return -1;
    return (game / 2) % int(setup_.openings.size());
}

GameSetup Match::nextGame() const
{
    const int game = played();
    GameSetup g;
    const int opening = openingOf(game);
    if (opening >= 0)
        g.start = setup_.openings[opening];
    const int white = whiteOf(game);
    g.engines[White] = setup_.engines[white];
    g.engines[Black] = setup_.engines[1 - white];
    // The same engine on both sides: keep the two apart in names and PGNs.
    g.engines[White]->name = name(white);
    g.engines[Black]->name = name(1 - white);
    g.timeControl = setup_.timeControl;
    g.anarchy = setup_.anarchy;
    g.event = "VerXgine match";
    g.round = QString::number(game + 1);
    return g;
}

bool Match::record(Result result, Termination termination, int plies)
{
    if (result == Result::Unfinished || isFinished())
        return false;
    const int game = played();
    records_.push_back({whiteOf(game), openingOf(game), result, termination, plies});
    return true;
}

double Match::scoreForA(const Record &r)
{
    if (r.result == Result::Draw)
        return 0.5;
    const bool whiteWon = r.result == Result::WhiteWins;
    return (whiteWon == (r.white == 0)) ? 1 : 0;
}

int Match::wins() const
{
    int n = 0;
    for (const Record &r : records_)
        n += scoreForA(r) == 1;
    return n;
}

int Match::draws() const
{
    int n = 0;
    for (const Record &r : records_)
        n += scoreForA(r) == 0.5;
    return n;
}

int Match::losses() const
{
    int n = 0;
    for (const Record &r : records_)
        n += scoreForA(r) == 0;
    return n;
}
