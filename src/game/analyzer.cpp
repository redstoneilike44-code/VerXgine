#include "game/analyzer.h"

using namespace chess;

Analyzer::Analyzer(QObject *parent) : QObject(parent) {}

Analyzer::~Analyzer()
{
    stop();
}

void Analyzer::start(const EngineConfig &config, const QMap<QString, QString> &overrides)
{
    stop();
    engine_ = new UciEngine(config, this);
    const QString name = engine_->name();
    connect(engine_, &UciEngine::lineSent, this, [this, name](const QString &l) {
        // Info counts only after this position's "go": lines still coming from the
        // previous search (between our stop and its bestmove) are about another position.
        if (l.startsWith("go "))
            searching_ = true;
        emit engineLine(name, true, l);
    });
    connect(engine_, &UciEngine::lineReceived, this, [this, name](const QString &l) { emit engineLine(name, false, l); });
    connect(engine_, &UciEngine::info, this, [this](const SearchInfo &i) {
        if (searching_)
            emit info(i);
    });
    connect(engine_, &UciEngine::ready, this, [this] {
        engineReady_ = true;
        if (hasPosition_)
            analyzeNow();
    });
    connect(engine_, &UciEngine::restarted, this, [this, name](const QString &r) { emit message(name + ": " + r); });
    connect(engine_, &UciEngine::failed, this, [this](const QString &reason) {
        emit failed(reason);
        stop();
    });
    // A bestmove while analyzing "infinitely" (some engines stop at a forced mate) needs
    // nothing: the last info stays shown until the position changes.
    engine_->start(overrides);
}

void Analyzer::stop()
{
    if (!engine_)
        return;
    engine_->disconnect(this);
    engine_->quit();
    engine_->deleteLater();
    engine_ = nullptr;
    engineReady_ = false;
    searching_ = false;
}

void Analyzer::setPosition(const Position &pos)
{
    if (hasPosition_ && pos.fen() == position_.fen())
        return;
    position_ = pos;
    hasPosition_ = true;
    ++searchId_;
    if (engine_ && engineReady_)
        analyzeNow();
}

void Analyzer::analyzeNow()
{
    searching_ = false;
    engine_->stop();  // the next "go" waits for the old search's bestmove
    if (!position_.problem().empty()) {
        emit paused("not legal chess: " + QString::fromStdString(position_.problem()));
        return;
    }
    if (!position_.hasLegalMoves()) {
        emit paused(position_.inCheck() ? "checkmate" : "stalemate");
        return;
    }
    engine_->go("position fen " + QString::fromStdString(position_.fen()), "go infinite");
}
