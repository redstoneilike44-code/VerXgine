#include "uci/uciengine.h"

#include <QRegularExpression>

#include <algorithm>
#include <climits>

namespace {

constexpr int HandshakeTimeoutMs = 15000;

QStringList tokens(const QString &line)
{
    return line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
}

} // namespace

bool UciOption::parse(const QString &line, UciOption &out)
{
    // Names and values may contain spaces, so collect words until the next keyword.
    static const QStringList keywords = {"name", "type", "default", "min", "max", "var"};
    const QStringList t = tokens(line);
    if (t.isEmpty() || t.first() != "option")
        return false;
    UciOption o;
    QString key, type;
    QStringList words;
    auto flush = [&] {
        QString value = words.join(' ');
        if (key == "name") o.name = value;
        else if (key == "type") type = value;
        else if (key == "default") o.defaultValue = value == "<empty>" ? QString() : value;
        // Some engines declare limits beyond 32 bits; clamp instead of failing to 0.
        else if (key == "min") o.min = int(std::clamp<qint64>(value.toLongLong(), INT_MIN, INT_MAX));
        else if (key == "max") o.max = int(std::clamp<qint64>(value.toLongLong(), INT_MIN, INT_MAX));
        else if (key == "var") o.vars << value;
        words.clear();
    };
    for (int i = 1; i < t.size(); ++i) {
        if (keywords.contains(t[i])) {
            if (!key.isEmpty())
                flush();
            key = t[i];
        } else {
            words << t[i];
        }
    }
    if (!key.isEmpty())
        flush();
    if (o.name.isEmpty())
        return false;
    if (type == "spin") o.type = Type::Spin;
    else if (type == "check") o.type = Type::Check;
    else if (type == "combo") o.type = Type::Combo;
    else if (type == "button") o.type = Type::Button;
    else o.type = Type::String;
    out = o;
    return true;
}

SearchInfo SearchInfo::parse(const QString &line)
{
    SearchInfo s;
    const QStringList t = tokens(line);
    for (int i = 1; i < t.size(); ++i) {
        const QString &k = t[i];
        auto next = [&]() -> QString { return i + 1 < t.size() ? t[++i] : QString(); };
        if (k == "depth") s.depth = next().toInt();
        else if (k == "seldepth") s.seldepth = next().toInt();
        else if (k == "multipv") s.multipv = next().toInt();
        else if (k == "nodes") s.nodes = next().toLongLong();
        else if (k == "nps") s.nps = next().toLongLong();
        else if (k == "time") s.timeMs = next().toLongLong();
        else if (k == "score") {
            QString kind = next();
            s.hasScore = true;
            s.mate = kind == "mate";
            s.score = next().toInt();
        } else if (k == "lowerbound") s.lowerbound = true;
        else if (k == "upperbound") s.upperbound = true;
        else if (k == "pv") {
            s.pv = t.mid(i + 1);
            break;  // pv runs to the end of the line
        } else if (k == "string") {
            s.string = t.mid(i + 1).join(' ');
            break;
        } else if (k == "currmove" || k == "currmovenumber" || k == "hashfull" || k == "tbhits"
                   || k == "cpuload" || k == "refutation" || k == "currline") {
            next();  // single-value fields we do not show
        } else if (k == "wdl") {
            i += 3;
        }
    }
    return s;
}

UciEngine::UciEngine(const EngineConfig &config, QObject *parent) : QObject(parent), config_(config)
{
    handshakeTimer_ = new QTimer(this);
    handshakeTimer_->setSingleShot(true);
    connect(handshakeTimer_, &QTimer::timeout, this, [this] {
        fail(state_ == State::Starting ? "no \"uciok\" within 15 s" : "no \"readyok\" within 15 s");
    });
    stopTimer_ = new QTimer(this);
    stopTimer_->setSingleShot(true);
    connect(stopTimer_, &QTimer::timeout, this, [this] {
        if (state_ == State::Stopping)
            restart(QStringLiteral("no \"bestmove\" within %1 s after \"stop\": the engine was restarted")
                        .arg(stopTimeoutMs_ / 1000.0));
    });
}

UciEngine::~UciEngine()
{
    if (process_ && process_->state() != QProcess::NotRunning) {
        // Shutdown is the one place a short wait is acceptable: the game is gone already.
        process_->disconnect(this);
        process_->write("quit\n");
        if (!process_->waitForFinished(500))
            process_->kill();
        process_->waitForFinished(500);
    }
}

void UciEngine::start(const QMap<QString, QString> &overrides)
{
    if (state_ != State::NotStarted)
        return;
    overrides_ = overrides;
    process_ = new QProcess(this);
    process_->setProgram(config_.command);
    process_->setArguments(config_.arguments);
    process_->setWorkingDirectory(config_.effectiveWorkingDirectory());

    connect(process_, &QProcess::readyReadStandardOutput, this, &UciEngine::onReadyRead);
    connect(process_, &QProcess::readyReadStandardError, this, [this] {
        for (const QByteArray &l : process_->readAllStandardError().split('\n'))
            if (!l.trimmed().isEmpty())
                emit lineReceived("[stderr] " + QString::fromUtf8(l.trimmed()));
    });
    connect(process_, &QProcess::started, this, [this] { send("uci"); });
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            fail("could not start " + config_.command + ": " + process_->errorString());
    });
    connect(process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (state_ == State::Dead)
            return;
        fail(status == QProcess::CrashExit ? "the engine crashed"
                                           : QStringLiteral("the engine exited (code %1)").arg(code));
    });

    state_ = State::Starting;
    handshakeTimer_->start(HandshakeTimeoutMs);
    process_->start();
}

void UciEngine::send(const QString &line)
{
    if (!process_ || process_->state() != QProcess::Running)
        return;
    process_->write(line.toUtf8() + '\n');
    emit lineSent(line);
}

void UciEngine::onReadyRead()
{
    // handleLine() can end the game, which quits this engine and drops process_.
    while (process_ && process_->canReadLine()) {
        QString line = QString::fromUtf8(process_->readLine()).trimmed();
        if (!line.isEmpty())
            handleLine(line);
    }
}

void UciEngine::handleLine(const QString &line)
{
    emit lineReceived(line);
    const QString cmd = line.section(' ', 0, 0);

    if (cmd == "info") {
        if (state_ == State::Thinking)
            emit info(SearchInfo::parse(line));
    } else if (cmd == "bestmove") {
        QString move = line.section(' ', 1, 1, QString::SectionSkipEmpty);
        bool wanted = state_ == State::Thinking;
        if (state_ == State::Thinking || state_ == State::Stopping)
            state_ = State::Idle;
        stopTimer_->stop();
        if (wanted)
            emit bestMove(move.isEmpty() ? "(none)" : move);
        else
            sendPendingGo();
    } else if (cmd == "id" && line.section(' ', 1, 1) == "name") {
        idName_ = line.section(' ', 2);
    } else if (cmd == "option") {
        UciOption o;
        if (UciOption::parse(line, o))
            options_ << o;
    } else if (cmd == "uciok" && state_ == State::Starting) {
        // Saved options first, then the per-game overrides on top.
        QMap<QString, QString> values = config_.options;
        for (auto it = overrides_.begin(); it != overrides_.end(); ++it)
            values.insert(it.key(), it.value());
        for (const UciOption &o : options_) {
            if (!values.contains(o.name))
                continue;
            if (o.type == UciOption::Type::Button)
                send("setoption name " + o.name);
            else
                send("setoption name " + o.name + " value " + values.value(o.name));
        }
        send("ucinewgame");
        send("isready");
        state_ = State::Initializing;
        handshakeTimer_->start(HandshakeTimeoutMs);
    } else if (cmd == "readyok" && state_ == State::Initializing) {
        handshakeTimer_->stop();
        state_ = State::Idle;
        if (!readyEmitted_) {
            readyEmitted_ = true;
            emit ready();
        }
        sendPendingGo();
    }
}

void UciEngine::go(const QString &positionCommand, const QString &goCommand)
{
    pendingPosition_ = positionCommand;
    pendingGo_ = goCommand;
    hasPendingGo_ = true;
    sendPendingGo();
}

void UciEngine::sendPendingGo()
{
    if (!hasPendingGo_ || state_ != State::Idle)
        return;
    hasPendingGo_ = false;
    send(pendingPosition_);
    send(pendingGo_);
    state_ = State::Thinking;
}

void UciEngine::stop()
{
    hasPendingGo_ = false;
    if (state_ == State::Thinking) {
        send("stop");
        state_ = State::Stopping;
        stopTimer_->start(stopTimeoutMs_);
    }
}

void UciEngine::restart(const QString &reason)
{
    ++restarts_;
    // Kill the hung process quietly: its exit is expected, not a failure.
    if (process_) {
        QProcess *p = process_;
        process_ = nullptr;
        p->disconnect(this);
        p->kill();
        p->setParent(nullptr);
        connect(p, &QProcess::finished, p, &QObject::deleteLater);
    }
    options_.clear();  // declared again in the new handshake
    state_ = State::NotStarted;
    emit restarted(reason);
    start(overrides_);  // the pending go (if any) is sent after readyok
}

void UciEngine::quit()
{
    hasPendingGo_ = false;
    handshakeTimer_->stop();
    stopTimer_->stop();
    state_ = State::Dead;  // an exit from here on is expected, not a failure
    if (!process_ || process_->state() == QProcess::NotRunning)
        return;
    send("quit");
    // Hand the process off so this object can be deleted at once: the process
    // cleans itself up when it exits, and is killed if it ignores "quit".
    QProcess *p = process_;
    process_ = nullptr;
    p->disconnect(this);
    p->setParent(nullptr);
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    QTimer::singleShot(2000, p, [p] {
        if (p->state() != QProcess::NotRunning)
            p->kill();
    });
}

void UciEngine::fail(const QString &reason)
{
    if (state_ == State::Dead)
        return;
    state_ = State::Dead;
    hasPendingGo_ = false;
    handshakeTimer_->stop();
    stopTimer_->stop();
    if (process_ && process_->state() != QProcess::NotRunning)
        process_->kill();
    emit failed(reason);
}
