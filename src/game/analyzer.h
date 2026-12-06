// Analysis mode: one engine thinks about the shown position all the time
// ("go infinite"), and starts over whenever another position is shown.
#pragma once

#include "chess/position.h"
#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QObject>

class Analyzer : public QObject {
    Q_OBJECT
public:
    explicit Analyzer(QObject *parent = nullptr);
    ~Analyzer() override;

    // Starts the engine (it analyzes once a position is set); stop() ends it.
    void start(const EngineConfig &engine, const QMap<QString, QString> &overrides = {});
    void stop();
    bool isRunning() const { return engine_ != nullptr; }
    QString engineName() const { return engine_ ? engine_->name() : QString(); }

    // Analyzes `pos` from now on. Positions an engine cannot be asked about
    // (no legal moves, or not legal chess, e.g. after anarchy moves) are not
    // sent: the reason goes to paused() instead.
    void setPosition(const chess::Position &pos);
    const chess::Position &position() const { return position_; }
    // Counts the positions analyzed; info for an older one never shows up.
    int searchId() const { return searchId_; }

signals:
    void info(const SearchInfo &info);           // for position()
    void paused(const QString &reason);          // "checkmate", "not legal chess: ..."
    void engineLine(const QString &engine, bool sent, const QString &line);
    void failed(const QString &reason);
    void message(const QString &text);           // e.g. the engine hung and was restarted

private:
    void analyzeNow();

    UciEngine *engine_ = nullptr;
    chess::Position position_;
    bool hasPosition_ = false;
    bool engineReady_ = false;  // handshake done: it takes positions (a go waits for a running stop)
    bool searching_ = false;  // the current position's "go" has gone out: its info counts
    int searchId_ = 0;
};
