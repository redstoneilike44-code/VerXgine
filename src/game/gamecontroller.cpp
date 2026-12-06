#include "game/gamecontroller.h"
#include "chess/san.h"

#include <QRegularExpression>
#include <QTimer>

#include <cmath>

using namespace chess;

namespace {

// Extra time a fixed-time engine gets before it is considered hung.
constexpr qint64 WatchdogGraceMs = 5000;

bool onlyKing(const Position &pos, Color c)
{
    for (Square s = 0; s < 64; ++s) {
        Piece p = pos.at(s);
        if (p != NoPiece && colorOf(p) == c && typeOf(p) != King)
            return false;
    }
    return true;
}

} // namespace

GameController::GameController(QObject *parent) : QObject(parent)
{
    flagTimer_ = new QTimer(this);
    flagTimer_->setInterval(50);
    connect(flagTimer_, &QTimer::timeout, this, &GameController::checkFlag);
    watchdog_ = new QTimer(this);
    watchdog_->setSingleShot(true);
    connect(watchdog_, &QTimer::timeout, this, [this] {
        Color side = game_.position().sideToMove();
        loseFor(side, Termination::Timeout);
        emit message(playerName(side) + " did not answer in time.");
    });
}

GameController::~GameController()
{
    destroyEngines();
}

GameController::Mode GameController::mode() const
{
    int engines = setup_.engines[White].has_value() + setup_.engines[Black].has_value();
    return engines == 0 ? Mode::HumanVsHuman : engines == 1 ? Mode::HumanVsEngine : Mode::EngineVsEngine;
}

void GameController::destroyEngines()
{
    for (UciEngine *&e : engines_) {
        if (!e)
            continue;
        e->disconnect(this);
        e->quit();
        e->deleteLater();
        e = nullptr;
    }
}

void GameController::newGame(const Position &start)
{
    GameSetup s;
    s.start = start;
    newGame(s);
}

void GameController::newGame(const GameSetup &setup)
{
    destroyEngines();
    flagTimer_->stop();
    watchdog_->stop();
    clockRunning_ = false;

    setup_ = setup;
    loaded_.reset();
    game_.reset(setup.start);
    moveInfo_.clear();
    moveTimes_.clear();
    refereePlies_.clear();
    searchInfo_.reset();
    startTime_ = QDateTime::currentDateTime();
    viewPly_ = 0;
    remaining_ = {setup.timeControl.baseMs, setup.timeControl.baseMs};
    running_ = !game_.isOver();
    startingEngines_ = false;

    if (running_) {
        for (Color c : {White, Black}) {
            if (!setup_.engines[c])
                continue;
            auto *e = new UciEngine(*setup_.engines[c], this);
            engines_[c] = e;
            const QString name = e->name();
            connect(e, &UciEngine::lineSent, this, [this, c, name](const QString &l) { emit engineLine(c, name, true, l); });
            connect(e, &UciEngine::lineReceived, this, [this, c, name](const QString &l) { emit engineLine(c, name, false, l); });
            connect(e, &UciEngine::info, this, [this, c](const SearchInfo &i) {
                if (!running_ || game_.position().sideToMove() != c)
                    return;
                // Keep the deepest scored line: that is what the engine's move is based on.
                if (i.hasScore && !i.pv.isEmpty())
                    searchInfo_ = i;
                emit engineInfo(c, i);
            });
            connect(e, &UciEngine::bestMove, this, [this, c](const QString &m) { onBestMove(c, m); });
            connect(e, &UciEngine::failed, this, [this, c](const QString &r) { onEngineFailed(c, r); });
            connect(e, &UciEngine::ready, this, &GameController::onEngineReady);
            connect(e, &UciEngine::restarted, this, [this, e](const QString &r) { emit message(e->name() + ": " + r); });
            startingEngines_ = true;
        }
        // Anarchy: engines that can play illegal moves should really send them
        // (Blunderbuss only does with IllegalEndsGame on). Undeclared options are skipped.
        QMap<QString, QString> overrides;
        if (setup_.anarchy)
            overrides.insert("IllegalEndsGame", "true");
        if (searchTree_)
            overrides.insert("ShowTree", "true");
        treeOptionPending_ = {false, false};
        // Both engines may be the same program: each still gets its own process.
        for (UciEngine *e : engines_)
            if (e)
                e->start(overrides);
    }

    emit movesChanged();
    emit viewChanged();
    if (game_.isOver())  // e.g. a pasted FEN that is already mate
        emit gameOver();
    else if (!startingEngines_)
        startTurn();
}

void GameController::onEngineReady()
{
    for (UciEngine *e : engines_)
        if (e && !e->isReady())
            return;
    if (!startingEngines_ || !running_)
        return;
    // The clocks only start once every engine is loaded, so slow startups cost nothing.
    startingEngines_ = false;
    emit viewChanged();
    startTurn();
}

void GameController::stopGame()
{
    if (!running_)
        return;
    finish(Result::Unfinished, Termination::Adjourned);
}

void GameController::loadGame(const PgnGame &pgn)
{
    if (running_)
        finish(Result::Unfinished, Termination::Adjourned);
    destroyEngines();
    setup_ = GameSetup();
    setup_.start = pgn.game.startPosition();
    setup_.anarchy = pgn.tag("Variant") == "VerXgine anarchy";
    loaded_ = pgn;
    game_ = pgn.game;
    running_ = startingEngines_ = clockRunning_ = false;
    remaining_ = {0, 0};
    searchInfo_.reset();
    refereePlies_.clear();
    moveInfo_.assign(game_.plyCount(), std::nullopt);
    moveTimes_.assign(game_.plyCount(), -1);
    startTime_ = QDateTime::currentDateTime();
    static const QRegularExpression evalRe(R"(^([+-])(M?)(\d+(?:\.\d+)?)/(\d+))");
    for (int ply = 1; ply <= game_.plyCount() && ply <= int(pgn.comments.size()); ++ply) {
        const QString c = QString::fromStdString(pgn.comments[ply - 1]);
        if (c == "referee captures the hanging king")
            refereePlies_.insert(ply);
        // Our own comment format, eval from White's view: "+0.35/16 1.2s", "-M3/20".
        const QRegularExpressionMatch m = evalRe.match(c);
        if (!m.hasMatch())
            continue;
        SearchInfo info;
        info.hasScore = true;
        info.mate = !m.captured(2).isEmpty();
        const double v = m.captured(3).toDouble() * (m.captured(1) == "-" ? -1 : 1);
        const int white = info.mate ? int(v) : qRound(v * 100);
        // SearchInfo scores are from the mover's view, as engines send them.
        info.score = game_.positionAt(ply - 1).sideToMove() == White ? white : -white;
        info.depth = m.captured(4).toInt();
        moveInfo_[ply - 1] = info;
    }
    viewPly_ = game_.plyCount();
    emit movesChanged();
    emit viewChanged();
}

void GameController::setSearchTree(bool on)
{
    if (on == searchTree_)
        return;
    searchTree_ = on;
    for (Color c : {White, Black}) {
        UciEngine *e = engines_[c];
        if (!e || e->state() == UciEngine::State::NotStarted || e->state() == UciEngine::State::Starting
            || e->state() == UciEngine::State::Initializing)
            continue;  // still starting: it will get the option with the others in start()
        // UCI forbids setoption during a search: wait for the next one.
        if (e->state() == UciEngine::State::Idle)
            sendTreeOption(c);
        else
            treeOptionPending_[c] = true;
    }
}

void GameController::sendTreeOption(Color c)
{
    treeOptionPending_[c] = false;
    UciEngine *e = engines_[c];
    if (!e)
        return;
    for (const UciOption &o : e->options())
        if (o.name == "ShowTree") {
            e->sendRaw(QStringLiteral("setoption name ShowTree value %1").arg(searchTree_ ? "true" : "false"));
            return;
        }
}

std::optional<Color> GameController::resigningSide() const
{
    if (!running_ || startingEngines_ || game_.isOver())
        return std::nullopt;
    switch (mode()) {
    case Mode::HumanVsHuman: return game_.position().sideToMove();
    case Mode::HumanVsEngine: return setup_.isHuman(White) ? White : Black;
    default: return std::nullopt;
    }
}

void GameController::resign()
{
    if (auto side = resigningSide()) {
        stopClock();  // charges the thinking time; may itself end the game on time
        if (running_)
            loseFor(*side, Termination::Resignation);
    }
}

void GameController::setViewPly(int ply)
{
    ply = qBound(0, ply, game_.plyCount());
    if (ply == viewPly_)
        return;
    viewPly_ = ply;
    emit viewChanged();
}

bool GameController::isHumanTurnNow() const
{
    // Moving while browsing an old position would silently rewrite history, so it is not allowed.
    return running_ && !startingEngines_ && isAtLatestPly() && !game_.isOver()
           && setup_.isHuman(game_.position().sideToMove());
}

std::vector<Move> GameController::humanMoves() const
{
    if (!isHumanTurnNow())
        return {};
    return game_.position().legalMoves();
}

bool GameController::humanCanMoveFreely() const
{
    return setup_.anarchy && isHumanTurnNow();
}

bool GameController::playHumanMove(const Move &m)
{
    if (!isHumanTurnNow())
        return false;
    if (!game_.position().isLegal(m) && !(setup_.anarchy && isPlayableAnarchyMove(m)))
        return false;
    commitMove(m);
    return true;
}

bool GameController::isPlayableAnarchyMove(const Move &m) const
{
    if (m.from < 0 || m.from > 63 || m.to < 0 || m.to > 63 || m.from == m.to)
        return false;
    const Piece p = game_.position().at(m.from);
    return p != NoPiece && colorOf(p) == game_.position().sideToMove();
}

void GameController::startTurn()
{
    if (!running_)
        return;
    // The referee acts before anyone is asked to move: an engine facing a
    // position where it could take the king may freeze or crash.
    if (setup_.anarchy && runAnarchyReferee())
        return;
    moveTimer_.start();
    if (setup_.timeControl.hasClock()) {
        turnTimer_.start();
        clockRunning_ = true;
        flagTimer_->start();
    }
    if (!setup_.isHuman(game_.position().sideToMove()))
        requestEngineMove();
}

QString GameController::positionCommand() const
{
    // Anarchy: only the current FEN. Engines replay a move list with their own
    // rules, and cannot replay a move those rules forbid.
    if (setup_.anarchy)
        return "position fen " + QString::fromStdString(game_.position().fen());
    // Normal games send the move list, so engines see repetitions.
    const std::string startFen = game_.startPosition().fen();
    QString cmd = startFen == Position::StartFen ? QStringLiteral("position startpos")
                                                 : "position fen " + QString::fromStdString(startFen);
    if (game_.plyCount() > 0) {
        cmd += " moves";
        for (const PlayedMove &pm : game_.moves())
            cmd += ' ' + QString::fromStdString(pm.move.uci());
    }
    return cmd;
}

QString GameController::goCommand() const
{
    const TimeControl &tc = setup_.timeControl;
    if (tc.type == TimeControl::Type::Clock)
        return QStringLiteral("go wtime %1 btime %2 winc %3 binc %3")
            .arg(qMax<qint64>(1, remaining_[White]))
            .arg(qMax<qint64>(1, remaining_[Black]))
            .arg(tc.incrementMs);
    if (tc.type == TimeControl::Type::MoveTime)
        return QStringLiteral("go movetime %1").arg(tc.moveTimeMs);
    return QStringLiteral("go movetime 1000");  // engines always need some limit
}

void GameController::requestEngineMove()
{
    Color side = game_.position().sideToMove();
    UciEngine *e = engines_[side];
    if (!e)
        return;
    searchInfo_.reset();
    if (treeOptionPending_[side] && e->state() == UciEngine::State::Idle)
        sendTreeOption(side);
    e->go(positionCommand(), goCommand());
    if (setup_.timeControl.type != TimeControl::Type::Clock) {
        qint64 limit = setup_.timeControl.type == TimeControl::Type::MoveTime ? setup_.timeControl.moveTimeMs : 1000;
        watchdog_->start(int(limit + WatchdogGraceMs));
    }
}

void GameController::onBestMove(Color side, const QString &uci)
{
    // Late answers (after a timeout or a new game) are ignored.
    if (!running_ || startingEngines_ || game_.position().sideToMove() != side)
        return;
    watchdog_->stop();
    Move m = Move::fromUci(uci.toStdString());
    const bool legal = !m.isNull() && game_.position().isLegal(m);
    if (!legal && setup_.anarchy && isPlayableAnarchyMove(m)) {
        commitMove(m);  // anarchy: played as sent
        return;
    }
    if (!legal) {
        emit message(setup_.anarchy
                         ? QStringLiteral("%1 sent a move that cannot be played even in anarchy: %2")
                               .arg(playerName(side), uci)
                         : QStringLiteral("%1 played an illegal move: %2").arg(playerName(side), uci));
        if (!stopClock())
            return;
        loseFor(side, Termination::IllegalMove);
        return;
    }
    commitMove(m);
}

void GameController::onEngineFailed(Color side, const QString &reason)
{
    emit message(playerName(side) + ": " + reason);
    if (running_)
        loseFor(side, Termination::EngineError);
}

bool GameController::stopClock()
{
    if (!clockRunning_)
        return true;
    Color side = game_.position().sideToMove();
    remaining_[side] -= turnTimer_.elapsed();
    clockRunning_ = false;
    flagTimer_->stop();
    if (remaining_[side] <= 0) {
        remaining_[side] = 0;
        loseFor(side, Termination::Timeout);
        return false;
    }
    remaining_[side] += setup_.timeControl.incrementMs;
    return true;
}

void GameController::commitMove(const Move &m)
{
    if (!stopClock())
        return;  // the move came too late
    appendMove(m, !setup_.isHuman(game_.position().sideToMove()));
    if (setup_.anarchy) {
        // Both engines always know the current position, as a FEN; the one to
        // move gets it again with its "go".
        const Color waiting = opposite(game_.position().sideToMove());
        if (UciEngine *e = engines_[waiting]; e && e->state() == UciEngine::State::Idle)
            e->sendRaw(positionCommand());
        if (runAnarchyReferee())
            return;
    }
    if (game_.isOver()) {
        finish(game_.result(), game_.termination());
        return;
    }
    startTurn();
}

void GameController::appendMove(const Move &m, bool byEngine, bool referee)
{
    const Position &pos = game_.position();
    const bool legal = pos.isLegal(m);
    if (legal && !game_.isOver()) {
        game_.play(m);
    } else {
        // Illegal (anarchy), or the referee's capture after the rules already
        // called the game: Game::play() would refuse both.
        Position next = pos;
        if (legal)
            next.makeMove(m);
        else
            next.makeAnarchyMove(m);
        game_.playForced(m, legal ? toSan(pos, m) : anarchySan(pos, m), legal, next);
    }
    moveInfo_.push_back(byEngine ? searchInfo_ : std::nullopt);
    moveTimes_.push_back(!referee && moveTimer_.isValid() ? moveTimer_.elapsed() : -1);
    if (referee)
        refereePlies_.insert(game_.plyCount());  // before the signals: the move list reads it
    searchInfo_.reset();
    viewPly_ = game_.plyCount();
    emit movesChanged();
    emit viewChanged();
}

bool GameController::runAnarchyReferee()
{
    if (!running_)
        return false;
    const Position &pos = game_.position();
    const Color toMove = pos.sideToMove(), justMoved = opposite(toMove);
    // A side without a king loses: it captured its own (or never had one).
    if (pos.kingSquare(justMoved) == NoSquare) {
        loseFor(justMoved, Termination::NoKing);
        return true;
    }
    if (pos.kingSquare(toMove) == NoSquare) {
        // The last move took the enemy king directly.
        loseFor(toMove, game_.plyCount() > 0 ? Termination::KingCaptured : Termination::NoKing);
        return true;
    }
    // The side that just moved left its king where it can be taken: take it.
    const Square king = pos.kingSquare(justMoved);
    const Square attacker = pos.cheapestAttacker(king, toMove);
    if (attacker == NoSquare)
        return false;
    clockRunning_ = false;  // the referee's move costs nobody time
    flagTimer_->stop();
    appendMove(Move{attacker, king, NoType}, false, true);
    emit message(QStringLiteral("Referee: %1 left its king hanging; %2 captures it.")
                     .arg(playerName(justMoved), playerName(toMove)));
    loseFor(justMoved, Termination::KingCaptured);
    return true;
}

void GameController::checkFlag()
{
    if (!clockRunning_)
        return;
    Color side = game_.position().sideToMove();
    if (remainingMs(side) <= 0) {
        stopClock();  // reports the timeout itself
    }
}

void GameController::loseFor(Color loser, Termination why)
{
    // Out of time against a lone king is a draw: the opponent could never mate.
    if (why == Termination::Timeout && onlyKing(game_.position(), opposite(loser))) {
        finish(Result::Draw, why);
        return;
    }
    finish(loser == White ? Result::BlackWins : Result::WhiteWins, why);
}

void GameController::finish(Result result, Termination why)
{
    if (!running_)
        return;
    running_ = false;
    startingEngines_ = false;
    if (clockRunning_) {
        remaining_[game_.position().sideToMove()] -= turnTimer_.elapsed();
        clockRunning_ = false;
    }
    flagTimer_->stop();
    watchdog_->stop();
    if (!game_.isOver() || game_.termination() != why)
        game_.setResult(result, why);
    destroyEngines();
    emit viewChanged();
    emit gameOver();
}

PgnGame GameController::toPgn() const
{
    if (loaded_)
        return *loaded_;  // saved again as it was read
    PgnGame pgn;
    pgn.game = game_;
    // No host or user names: a PGN gets shared, and "Human" says enough.
    auto name = [&](Color c) { return setup_.isHuman(c) ? std::string("Human") : setup_.engines[c]->name.toStdString(); };
    pgn.setTag("Event", setup_.event.isEmpty() ? std::string("VerXgine game") : setup_.event.toStdString());
    pgn.setTag("Site", "VerXgine");
    pgn.setTag("Date", startTime_.date().toString("yyyy.MM.dd").toStdString());
    pgn.setTag("Round", setup_.round.isEmpty() ? std::string("-") : setup_.round.toStdString());
    pgn.setTag("White", name(White));
    pgn.setTag("Black", name(Black));
    const TimeControl &tc = setup_.timeControl;
    // PGN's TimeControl tag: "60+2" (seconds + increment); "-" when there is none.
    // A fixed time per move has no standard form, so it goes in its own tag.
    if (tc.type == TimeControl::Type::Clock) {
        auto secs = [](qint64 ms) { return QString::number(ms / 1000.0, 'g', 10); };
        pgn.setTag("TimeControl", (secs(tc.baseMs) + "+" + secs(tc.incrementMs)).toStdString());
    } else {
        pgn.setTag("TimeControl", "-");
        if (tc.type == TimeControl::Type::MoveTime)
            pgn.setTag("MoveTime", tc.toString().toStdString());
    }
    pgn.setTag("PlyCount", std::to_string(game_.plyCount()));
    if (setup_.anarchy)
        pgn.setTag("Variant", "VerXgine anarchy");  // illegal moves inside: other programs cannot replay it

    for (int ply = 1; ply <= game_.plyCount(); ++ply) {
        std::string comment;
        if (auto info = moveInfo(ply); info && info->hasScore) {
            Color mover = game_.positionAt(ply - 1).sideToMove();
            int v = mover == White ? info->score : -info->score;
            if (info->mate)
                comment = (v >= 0 ? "+M" : "-M") + std::to_string(std::abs(v));
            else
                comment = QString::asprintf("%+.2f", v / 100.0).toStdString();
            comment += "/" + std::to_string(info->depth);
        }
        qint64 ms = ply <= int(moveTimes_.size()) ? moveTimes_[ply - 1] : -1;
        if (ms >= 0 && !setup_.isHuman(game_.positionAt(ply - 1).sideToMove())) {
            if (!comment.empty())
                comment += ' ';
            comment += QString::number(ms / 1000.0, 'f', ms < 10000 ? 2 : 1).toStdString() + "s";
        }
        if (isRefereeMove(ply))
            comment = "referee captures the hanging king";
        pgn.comments.push_back(comment);
    }
    return pgn;
}

QString GameController::pgnText() const
{
    return QString::fromStdString(writePgn(toPgn()));
}

QString GameController::suggestedFileName() const
{
    auto part = [&](Color c) {
        QString n = loaded_ ? playerName(c) : setup_.isHuman(c) ? QStringLiteral("Human") : setup_.engines[c]->name;
        return n.replace(QRegularExpression("[^A-Za-z0-9._-]+"), "_");
    };
    return QStringLiteral("%1_vs_%2_%3.pgn")
        .arg(part(White), part(Black), startTime_.toString("yyyy-MM-dd_HHmm"));
}

std::optional<SearchInfo> GameController::moveInfo(int ply) const
{
    if (ply < 1 || ply > int(moveInfo_.size()))
        return std::nullopt;
    return moveInfo_[ply - 1];
}

std::optional<SearchInfo> GameController::currentInfo() const
{
    return running_ ? searchInfo_ : std::nullopt;
}

qint64 GameController::remainingMs(Color c) const
{
    if (!setup_.timeControl.hasClock())
        return 0;
    qint64 r = remaining_[c];
    if (clockRunning_ && game_.position().sideToMove() == c)
        r -= turnTimer_.elapsed();
    return qMax<qint64>(0, r);
}

bool GameController::isClockRunning(Color c) const
{
    return clockRunning_ && game_.position().sideToMove() == c;
}

QString GameController::playerName(Color c) const
{
    if (loaded_) {
        const std::string n = loaded_->tag(c == White ? "White" : "Black");
        return n.empty() || n == "?" ? (c == White ? "White" : "Black") : QString::fromStdString(n);
    }
    if (setup_.engines[c])
        return setup_.engines[c]->name;
    if (mode() == Mode::HumanVsEngine)
        return "You";
    return c == White ? "White" : "Black";
}

QString GameController::statusText() const
{
    if (!game_.isOver()) {
        if (startingEngines_)
            return "Starting engines…";
        if (loaded_)
            return QStringLiteral("Loaded game  ·  %1 vs %2  ·  no result").arg(playerName(White), playerName(Black));
        if (!running_)
            return "Game stopped";
        Color side = game_.position().sideToMove();
        QString text = side == White ? "White to move" : "Black to move";
        if (setup_.anarchy)
            text = "Anarchy  ·  " + text;
        if (!setup_.isHuman(side))
            text += "  ·  " + playerName(side) + " is thinking";
        return text;
    }
    if (game_.termination() == Termination::Adjourned)
        return "*  ·  Game stopped";
    QString result = QString::fromStdString(resultString(game_.result()));
    QString reason = QString::fromStdString(terminationText(game_.termination()));
    QString who;
    // Same name on both sides ("Human" vs "Human", an engine against itself): say the color.
    const bool sameNames = playerName(White) == playerName(Black);
    auto winner = [&](Color c) {
        if (playerName(c) == "You")
            return QStringLiteral("You win");
        return (sameNames ? (c == White ? QStringLiteral("White") : QStringLiteral("Black")) : playerName(c)) + " wins";
    };
    switch (game_.result()) {
    case Result::WhiteWins: who = winner(White); break;
    case Result::BlackWins: who = winner(Black); break;
    default: who = "Draw"; break;
    }
    return reason.isEmpty() ? QStringLiteral("%1  ·  %2").arg(result, who)
                            : QStringLiteral("%1  ·  %2 by %3").arg(result, who, reason);
}
