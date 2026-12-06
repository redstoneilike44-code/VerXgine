// Board color presets. All bright, high-contrast pairs, never dark blue or violet,
// so the squares stay easy to tell apart (and from the cyan, orange, red and
// yellow markings) for eyes that mix up dark colors.
#pragma once

#include <QColor>
#include <QList>
#include <QString>

struct BoardTheme {
    QString id, name;
    QColor light, dark;

    static constexpr const char *DefaultId = "grey";
    static QList<BoardTheme> all();
    static BoardTheme byId(const QString &id);  // falls back to the default
};
