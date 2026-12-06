// One UCI engine process. Fully asynchronous: commands are written to the
// process and answers arrive as signals, so the GUI never waits on an engine.
#pragma once

#include "uci/engineconfig.h"

#include <QElapsedTimer>
#include <QList>
#include <QMap>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

struct UciOption {
    enum class Type { Spin, Check, Combo, String, Button };
    QString name;
    Type type = Type::String;
    QString defaultValue;
    int min = 0, max = 0;
    QStringList vars;  // combo choices

    // Parses the text after "option " ("name Hash type spin default 16 min 1 max 1024").
    static bool parse(const QString &line, UciOption &out);
};

// One "info" line. Scores are as the engine sends them: from the side to move.
struct SearchInfo {
    int depth = -1;
    int seldepth = -1;
    int multipv = 1;
    bool hasScore = false;
    bool mate = false;       // score is "mate N" (N moves, negative = getting mated)
    int score = 0;           // centipawns, or moves to mate
    bool lowerbound = false, upperbound = false;
    qint64 nodes = -1;
    qint64 nps = -1;
    qint64 timeMs = -1;
    QStringList pv;          // UCI moves
    QString string;          // "info string ..."

    static SearchInfo parse(const QString &line);  // line starts with "info"
};

class UciEngine : public QObject {
    Q_OBJECT
public:
    enum class State { NotStarted, Starting, Initializing, Idle, Thinking, Stopping, Dead };

    explicit UciEngine(const EngineConfig &config, QObject *parent = nullptr);
    ~UciEngine() override;

    const EngineConfig &config() const { return config_; }
    QString name() const { return config_.name; }
    QString idName() const { return idName_; }
    const QList<UciOption> &options() const { return options_; }
    State state() const { return state_; }
    bool isReady() const { return state_ == State::Idle || state_ == State::Thinking; }

    // Starts the process. The config's options are set, then `overrides`
    // (e.g. anarchy settings). Options the engine does not declare are skipped.
    void start(const QMap<QString, QString> &overrides = {});
    // Sends "position" and "go"; queued until the engine is ready.
    void go(const QString &positionCommand, const QString &goCommand);
    // Interrupts a search; its bestmove is then swallowed, not reported.
    // An engine that does not answer "stop" with "bestmove" within stopTimeoutMs()
    // is killed and started again (same options); a queued go is sent once it is
    // ready. restarted() says so; ready() is not emitted again.
    void stop();
    static constexpr int StopTimeoutMs = 1000;
    void setStopTimeout(int ms) { stopTimeoutMs_ = ms; }
    int stopTimeoutMs() const { return stopTimeoutMs_; }
    int restarts() const { return restarts_; }
    void quit();
    void sendRaw(const QString &line) { send(line); }

signals:
    void ready();                       // initialization finished (once)
    void bestMove(const QString &move); // "e2e4", "0000" or "(none)"
    void info(const SearchInfo &info);
    void lineSent(const QString &line);
    void lineReceived(const QString &line);
    void failed(const QString &reason); // crashed, could not start, or timed out (once)
    void restarted(const QString &reason); // hung on "stop": killed and started again

private:
    void send(const QString &line);
    void onReadyRead();
    void handleLine(const QString &line);
    void sendPendingGo();
    void fail(const QString &reason);

    EngineConfig config_;
    QProcess *process_ = nullptr;
    QTimer *handshakeTimer_ = nullptr;  // uciok/readyok must arrive in time
    QTimer *stopTimer_ = nullptr;       // bestmove must follow "stop" in time
    int stopTimeoutMs_ = StopTimeoutMs;
    int restarts_ = 0;
    void restart(const QString &reason);
    State state_ = State::NotStarted;
    QString idName_;
    QList<UciOption> options_;
    QMap<QString, QString> overrides_;
    bool readyEmitted_ = false;
    bool hasPendingGo_ = false;
    QString pendingPosition_, pendingGo_;
};
