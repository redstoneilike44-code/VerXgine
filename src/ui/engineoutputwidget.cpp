#include "ui/engineoutputwidget.h"
#include "chess/san.h"
#include "ui/evalbar.h"
#include "ui/theme.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace chess;

namespace {

constexpr int MaxRows = 300;
enum Column { Depth, Eval, Time, Nodes, Pv, ColumnCount };

QString formatTime(qint64 ms)
{
    if (ms < 0)
        return "-";
    if (ms < 60000)
        return QString::number(ms / 1000.0, 'f', 2) + "s";
    return QStringLiteral("%1:%2").arg(ms / 60000).arg(ms / 1000 % 60, 2, 10, QChar('0'));
}

} // namespace

QString formatNodes(qint64 n)
{
    if (n < 0)
        return "-";
    if (n >= 1'000'000)
        return QString::number(n / 1e6, 'f', n >= 100'000'000 ? 0 : 1) + "M";
    if (n >= 10'000)
        return QString::number(n / 1000) + "k";
    return QString::number(n);
}

QString pvToSan(Position pos, const QStringList &pv, int maxMoves)
{
    // Move numbers make long lines readable: "12. Nf3 Nc6 13. Bb5".
    QStringList out;
    for (const QString &uci : pv) {
        if (out.size() >= maxMoves * 2) {
            out << "…";
            break;
        }
        Move m = Move::fromUci(uci.toStdString());
        if (m.isNull() || !pos.isLegal(m))
            break;  // the engine's line does not fit this position (or is an anarchy line)
        if (pos.sideToMove() == White)
            out << QStringLiteral("%1.").arg(pos.fullmoveNumber());
        else if (out.isEmpty())
            out << QStringLiteral("%1...").arg(pos.fullmoveNumber());
        out << QString::fromStdString(toSan(pos, m));
        pos.makeMove(m);
    }
    return out.join(' ');
}

EngineOutputWidget::EngineOutputWidget(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);

    auto *header = new QHBoxLayout;
    title_ = new QLabel;
    QFont tf = title_->font();
    tf.setBold(true);
    tf.setPointSize(11);
    title_->setFont(tf);
    summary_ = new QLabel;
    summary_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    summary_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    header->addWidget(title_);
    header->addWidget(summary_, 1);
    v->addLayout(header);

    table_ = new QTableWidget(0, ColumnCount);
    table_->setHorizontalHeaderLabels({"Depth", "Eval", "Time", "Nodes", "Line"});
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(20);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setFocusPolicy(Qt::NoFocus);
    table_->setShowGrid(false);
    table_->setWordWrap(false);
    table_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto *h = table_->horizontalHeader();
    h->setHighlightSections(false);
    for (int c = Depth; c < Pv; ++c)
        h->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(Pv, QHeaderView::Stretch);
    v->addWidget(table_, 1);
    clear();
}

void EngineOutputWidget::setEngine(const QString &name, Color side)
{
    side_ = side;
    // A square in the side's color, outlined so the black one shows on the dark panel.
    title_->setText(QStringLiteral("<span style='color:%1'>%2</span> %3")
                        .arg(side == White ? "#f0f0f0" : "#a8a8a8", side == White ? "□" : "■",
                             name.toHtmlEscaped()));
    clear();
}

void EngineOutputWidget::setTitle(const QString &title)
{
    title_->setText(title.toHtmlEscaped());
    clear();
}

void EngineOutputWidget::showNote(const QString &note)
{
    table_->setRowCount(0);
    ply_ = -1;
    summary_->setText(QStringLiteral("<span style='color:%1'>%2</span>").arg(theme::Yellow.name(), note.toHtmlEscaped()));
    summary_->setToolTip(QString());
}

QString EngineOutputWidget::summaryText() const
{
    return summary_->text();
}

int EngineOutputWidget::lineCount() const
{
    return table_->rowCount();
}

void EngineOutputWidget::clear()
{
    table_->setRowCount(0);
    summary_->setText("waiting");
    ply_ = -1;
}

void EngineOutputWidget::addInfo(const SearchInfo &info, const Position &root, int ply)
{
    if (info.depth < 0 || info.pv.isEmpty())
        return;  // "info string", currmove updates and the like
    if (ply != ply_) {
        table_->setRowCount(0);  // a new search: start a fresh table
        ply_ = ply;
    }
    const auto eval = Evaluation::fromInfo(info, root.sideToMove());
    const QString evalText = eval ? eval->text() + (info.lowerbound ? "↑" : info.upperbound ? "↓" : "") : "?";
    const QString depth = info.seldepth > 0 ? QStringLiteral("%1/%2").arg(info.depth).arg(info.seldepth)
                                            : QString::number(info.depth);

    table_->insertRow(0);  // newest line on top, where the eye is
    const QStringList cells = {depth, evalText, formatTime(info.timeMs), formatNodes(info.nodes),
                               pvToSan(root, info.pv)};
    for (int c = 0; c < ColumnCount; ++c) {
        auto *it = new QTableWidgetItem(cells[c]);
        if (c != Pv)
            it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        else
            it->setToolTip(pvToSan(root, info.pv, 60));  // the full line, when the cell cuts it off
        table_->setItem(0, c, it);
    }
    if (table_->rowCount() > MaxRows)
        table_->setRowCount(MaxRows);

    QString nps = info.nps > 0 ? formatNodes(info.nps) + "/s" : QString();
    summary_->setText(QStringLiteral("d%1&nbsp;&nbsp;<b style='color:%2'>%3</b>&nbsp;&nbsp;%4&nbsp;&nbsp;%5")
                          .arg(info.depth)
                          .arg(theme::Text.name(), evalText, formatNodes(info.nodes), nps));
    summary_->setToolTip(QStringLiteral("depth %1, eval %2 (White's view), %3 nodes, %4 nodes per second")
                             .arg(info.depth).arg(evalText).arg(info.nodes).arg(info.nps));
}
