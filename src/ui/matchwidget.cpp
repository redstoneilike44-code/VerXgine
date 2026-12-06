#include "ui/matchwidget.h"
#include "ui/theme.h"

#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace chess;

MatchWidget::MatchWidget(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(6, 6, 6, 6);
    title_ = new QLabel;
    QFont tf = title_->font();
    tf.setBold(true);
    tf.setPointSize(12);
    title_->setFont(tf);
    score_ = new QLabel;
    score_->setTextFormat(Qt::RichText);
    score_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    state_ = new QLabel;
    state_->setStyleSheet("color: #a8a8a8;");
    table_ = new QTableWidget(0, 6);
    table_->setHorizontalHeaderLabels({"#", "White", "Black", "Opening", "Result", "How"});
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(20);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setFocusPolicy(Qt::NoFocus);
    table_->setShowGrid(false);
    auto *h = table_->horizontalHeader();
    for (int c = 0; c < 5; ++c)
        h->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(5, QHeaderView::Stretch);
    v->addWidget(title_);
    v->addWidget(score_);
    v->addWidget(state_);
    v->addWidget(table_, 1);
}

void MatchWidget::show(const Match &m, bool running, const QString &state)
{
    title_->setText(QStringLiteral("%1  vs  %2").arg(m.name(0).toHtmlEscaped(), m.name(1).toHtmlEscaped()));
    const int n = m.played();
    const EloEstimate e = m.elo();
    const QString pct = n ? QString::number(100.0 * m.points() / n, 'f', 1) + " %" : QStringLiteral("–");
    // Bright colors only: green-ish cyan for wins, red for losses, plain text for draws.
    score_->setText(QStringLiteral("<b>%1</b>: <span style='color:%2'>+%3</span> =%4 "
                                   "<span style='color:%5'>-%6</span> &nbsp; %7 / %8 &nbsp; (%9)<br>"
                                   "Elo %10 &nbsp; LOS %11")
                        .arg(m.name(0).toHtmlEscaped(), theme::Cyan.name())
                        .arg(m.wins())
                        .arg(m.draws())
                        .arg(theme::Red.name())
                        .arg(m.losses())
                        .arg(m.points())
                        .arg(n)
                        .arg(pct, e.text(), n && m.wins() + m.losses() ? QString::number(qRound(e.los * 100)) + " %"
                                                                       : QStringLiteral("–")));
    score_->setToolTip("From " + m.name(0) + "'s point of view. Elo: estimated difference with a 95 % margin. "
                       "LOS: likelihood that " + m.name(0) + " is really the stronger engine.");
    state_->setText(state.isEmpty() ? (running ? QStringLiteral("Game %1 of %2 running").arg(n + 1).arg(m.setup().games)
                                               : QStringLiteral("%1 of %2 games played").arg(n).arg(m.setup().games))
                                    : state);

    const int rows = n + (running ? 1 : 0);
    table_->setRowCount(rows);
    for (int i = 0; i < rows; ++i) {
        const bool done = i < n;
        const int white = m.whiteOf(i);
        const int opening = m.openingOf(i);
        QStringList cells = {QString::number(i + 1), m.name(white), m.name(1 - white),
                             opening < 0 ? QStringLiteral("start") : QString::number(opening + 1), "…", ""};
        QColor color = theme::Text;
        if (done) {
            const Match::Record &r = m.records()[i];
            cells[4] = QString::fromStdString(resultString(r.result));
            const int moves = (r.plies + 1) / 2;
            cells[5] = QString::fromStdString(terminationText(r.termination))
                       + QStringLiteral(", %1 move%2").arg(moves).arg(moves == 1 ? "" : "s");
            const double s = Match::scoreForA(r);
            color = s == 1 ? theme::Cyan : s == 0 ? theme::Red : theme::Text;
        }
        for (int c = 0; c < 6; ++c) {
            auto *it = new QTableWidgetItem(cells[c]);
            if (c == 4)
                it->setForeground(color);
            if (c == 3 && opening >= 0)
                it->setToolTip(QString::fromStdString(m.setup().openings[opening].fen()));
            table_->setItem(i, c, it);
        }
    }
    if (rows)
        table_->scrollToItem(table_->item(rows - 1, 0));
}

QString MatchWidget::scoreText() const
{
    return score_->text();
}

int MatchWidget::rowCount() const
{
    return table_->rowCount();
}
