#include "ui/boardtheme.h"

QList<BoardTheme> BoardTheme::all()
{
    return {
        {"grey", "Grey", QColor("#dcdcdc"), QColor("#8e8e8e")},
        {"contrast", "High contrast", QColor("#ffffff"), QColor("#6e6e6e")},
        {"wood", "Wood", QColor("#f0d9b5"), QColor("#b58863")},
        {"green", "Green", QColor("#eeeed2"), QColor("#769656")},
        {"coral", "Coral", QColor("#f7e0d4"), QColor("#cf7f68")},
    };
}

BoardTheme BoardTheme::byId(const QString &id)
{
    const QList<BoardTheme> themes = all();
    for (const BoardTheme &t : themes)
        if (t.id == id)
            return t;
    return themes.first();
}
