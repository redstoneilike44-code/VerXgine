// Time controls: none (humans only), a fixed time per move, or a clock with increment ("5+0.05").
#pragma once

#include <QString>

struct TimeControl {
    enum class Type { None, MoveTime, Clock };
    Type type = Type::None;
    qint64 moveTimeMs = 1000;  // MoveTime: each engine move takes this long
    qint64 baseMs = 5 * 60 * 1000;  // Clock: starting time per side
    qint64 incrementMs = 0;         // Clock: added after each move

    static TimeControl moveTime(qint64 ms) { return {Type::MoveTime, ms, 0, 0}; }
    static TimeControl clock(qint64 baseMs, qint64 incMs) { return {Type::Clock, 0, baseMs, incMs}; }

    bool hasClock() const { return type == Type::Clock; }

    // "5+0.05" (minutes + seconds), "3+2", "1s/move", "none". Returns false if malformed.
    static bool parse(const QString &text, TimeControl &out);
    QString toString() const;  // in the same format parse() reads
};

// "4:59", "0:09.8" (tenths under 10 s, when it matters), "1:02:03".
QString formatClock(qint64 ms);
