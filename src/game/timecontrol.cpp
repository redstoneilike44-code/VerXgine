#include "game/timecontrol.h"

#include <QRegularExpression>

namespace {

// Shortest decimal form: 0.05 -> "0.05", 2.0 -> "2".
QString number(double v)
{
    return QString::number(v, 'g', 10);
}

} // namespace

bool TimeControl::parse(const QString &text, TimeControl &out)
{
    const QString s = text.trimmed().toLower();
    if (s == "none") {
        out = TimeControl();
        return true;
    }
    static const QRegularExpression perMove(R"(^(\d+(?:\.\d+)?)\s*s\s*/\s*move$)");
    static const QRegularExpression clock(R"(^(\d+(?:\.\d+)?)\s*\+\s*(\d+(?:\.\d+)?)$)");
    if (auto m = perMove.match(s); m.hasMatch()) {
        qint64 ms = qRound64(m.captured(1).toDouble() * 1000);
        if (ms <= 0)
            return false;
        out = moveTime(ms);
        return true;
    }
    if (auto m = clock.match(s); m.hasMatch()) {
        qint64 base = qRound64(m.captured(1).toDouble() * 60000);
        qint64 inc = qRound64(m.captured(2).toDouble() * 1000);
        if (base <= 0)
            return false;
        out = TimeControl::clock(base, inc);
        return true;
    }
    return false;
}

QString TimeControl::toString() const
{
    if (type == Type::None)
        return "none";
    if (type == Type::MoveTime)
        return number(moveTimeMs / 1000.0) + "s/move";
    return number(baseMs / 60000.0) + "+" + number(incrementMs / 1000.0);
}

QString formatClock(qint64 ms)
{
    if (ms < 0)
        ms = 0;
    // Under 10 seconds the tenths matter (fast engine games); above that they are noise.
    if (ms < 10000)
        return QStringLiteral("0:%1.%2").arg(ms / 1000, 2, 10, QChar('0')).arg((ms % 1000) / 100);
    qint64 s = ms / 1000;
    if (s >= 3600)
        return QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}
