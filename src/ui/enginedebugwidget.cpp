#include "ui/enginedebugwidget.h"
#include "ui/theme.h"

#include <QCheckBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

EngineDebugWidget::EngineDebugWidget(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(4, 2, 4, 4);
    v->setSpacing(2);

    auto *bar = new QHBoxLayout;
    hideInfo_ = new QCheckBox("Hide \"info\" lines");
    hideInfo_->setToolTip("Search progress lines are most of the traffic; hide them to see the protocol.");
    follow_ = new QCheckBox("Follow");
    follow_->setChecked(true);
    follow_->setToolTip("Keep scrolling to the newest line");
    auto *clearButton = new QPushButton("Clear");
    connect(clearButton, &QPushButton::clicked, this, &EngineDebugWidget::clear);
    auto *legend = new QLabel(QStringLiteral(
        "<span style='color:%1'>&gt; to engine</span>&nbsp;&nbsp; <span style='color:%2'>&lt; from engine</span>"
        "&nbsp;&nbsp; <span style='color:%3'>stderr</span>&nbsp;&nbsp; <span style='color:%4'>problem</span>")
                                  .arg(theme::Cyan.name(), theme::Text.name(), theme::Orange.name(),
                                       theme::Red.name()));
    bar->addWidget(hideInfo_);
    bar->addWidget(follow_);
    bar->addStretch(1);
    bar->addWidget(legend);
    bar->addSpacing(12);
    bar->addWidget(clearButton);
    v->addLayout(bar);

    view_ = new QPlainTextEdit;
    view_->setReadOnly(true);
    view_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view_->setMaximumBlockCount(20000);
    view_->setPlaceholderText("Raw UCI traffic will appear here.");
    view_->setLineWrapMode(QPlainTextEdit::NoWrap);
    v->addWidget(view_, 1);

    flushTimer_ = new QTimer(this);
    flushTimer_->setInterval(100);
    flushTimer_->setSingleShot(true);
    connect(flushTimer_, &QTimer::timeout, this, &EngineDebugWidget::flush);
}

void EngineDebugWidget::addLine(chess::Color side, const QString &engine, bool sent, const QString &line)
{
    if (hideInfo_->isChecked() && !sent && line.startsWith("info "))
        return;
    // A search tree line can be 40 KB of JSON: one per depth would swamp the panel.
    QString shown = line;
    if (shown.size() > 400)
        shown = shown.left(200) + QStringLiteral(" … (%1 characters in all)").arg(line.size());
    const bool err = line.startsWith("[stderr]");
    const QColor color = sent ? theme::Cyan : err ? theme::Orange : theme::Text;
    // "W" / "B" tells two copies of the same engine apart.
    // white-space: pre keeps the column spacing (HTML would collapse it).
    pending_ << QStringLiteral("<span style='white-space:pre'><span style='color:%1'>%2</span>  "
                               "<span style='color:%3'>%4 %5 %6  %7</span></span>")
                    .arg(theme::TextDim.name(), QTime::currentTime().toString("HH:mm:ss.zzz"), color.name(),
                         sent ? "&gt;" : "&lt;", side == chess::White ? "W" : "B", engine.toHtmlEscaped(),
                         shown.toHtmlEscaped());
    if (!flushTimer_->isActive())
        flushTimer_->start();
}

void EngineDebugWidget::addMessage(const QString &text)
{
    pending_ << QStringLiteral("<span style='white-space:pre'><span style='color:%1'>%2</span>  "
                               "<b style='color:%3'>!! %4</b></span>")
                    .arg(theme::TextDim.name(), QTime::currentTime().toString("HH:mm:ss.zzz"), theme::Red.name(),
                         text.toHtmlEscaped());
    if (!flushTimer_->isActive())
        flushTimer_->start();
}

void EngineDebugWidget::flush()
{
    if (pending_.isEmpty())
        return;
    QScrollBar *sb = view_->verticalScrollBar();
    const int keep = sb->value();
    for (const QString &l : std::as_const(pending_))
        view_->appendHtml(l);
    pending_.clear();
    if (follow_->isChecked())
        sb->setValue(sb->maximum());
    else
        sb->setValue(keep);
}

void EngineDebugWidget::clear()
{
    pending_.clear();
    view_->clear();
}

QString EngineDebugWidget::plainText()
{
    flush();
    return view_->toPlainText();
}
