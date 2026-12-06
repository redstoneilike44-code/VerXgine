#include "ui/evalbar.h"
#include "ui/theme.h"

#include <QPainter>

#include <cmath>

using namespace chess;

std::optional<Evaluation> Evaluation::fromInfo(const SearchInfo &info, Color mover)
{
    if (!info.hasScore)
        return std::nullopt;
    Evaluation e;
    e.mate = info.mate;
    int v = info.score;
    // "mate 0" means the mover is already mated: treat it as mated in one ply.
    if (info.mate && v == 0)
        v = -1;
    e.value = mover == White ? v : -v;
    return e;
}

QString Evaluation::text() const
{
    if (mate)
        return value >= 0 ? QStringLiteral("M%1").arg(value) : QStringLiteral("-M%1").arg(-value);
    return QString::asprintf("%+.2f", value / 100.0);
}

double Evaluation::whiteShare() const
{
    if (mate)
        return value >= 0 ? 1.0 : 0.0;
    // Lichess' winning-chances curve: +1.0 is about 59%, +3.0 about 75%, +6.0 about 90%.
    double chances = 2.0 / (1.0 + std::exp(-0.00368208 * value)) - 1.0;
    return 0.5 + 0.5 * chances;
}

EvalBar::EvalBar(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setFixedWidth(34);
    setToolTip("Engine evaluation (from White's side)");
}

void EvalBar::setEvaluation(const std::optional<Evaluation> &e)
{
    eval_ = e;
    setToolTip(e ? "Evaluation: " + e->text() : "No evaluation");
    update();
}

void EvalBar::setFlipped(bool flipped)
{
    flipped_ = flipped;
    update();
}

void EvalBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRect r = rect().adjusted(1, 1, -1, -1);
    // Without an evaluation the bar sits at even, but dimmed so it does not claim anything.
    const double share = eval_ ? eval_->whiteShare() : 0.5;
    const int whiteHeight = int(std::round(r.height() * share));

    const QColor white(0xf0, 0xf0, 0xf0), black(0x30, 0x30, 0x30);
    QRect whiteRect, blackRect;
    if (!flipped_) {  // White at the bottom, as on the board
        whiteRect = QRect(r.left(), r.bottom() - whiteHeight + 1, r.width(), whiteHeight);
        blackRect = QRect(r.left(), r.top(), r.width(), r.height() - whiteHeight);
    } else {
        whiteRect = QRect(r.left(), r.top(), r.width(), whiteHeight);
        blackRect = QRect(r.left(), r.top() + whiteHeight, r.width(), r.height() - whiteHeight);
    }
    p.fillRect(blackRect, eval_ ? black : black.lighter(110));
    p.fillRect(whiteRect, eval_ ? white : white.darker(140));

    // A bright midline marks "equal", so small advantages are easy to read.
    p.setPen(QPen(theme::Orange, 2));
    int mid = r.top() + r.height() / 2;
    p.drawLine(r.left(), mid, r.right(), mid);

    // Border keeps the dark part separate from the near-black background.
    p.setPen(QPen(QColor(0x88, 0x88, 0x88), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));

    if (!eval_)
        return;
    // The number sits at the winning side's end, in contrasting color.
    QFont f = font();
    f.setPixelSize(10);
    f.setBold(true);
    p.setFont(f);
    QString t = eval_->text();
    if (t.startsWith('+'))
        t.remove(0, 1);
    const bool whiteAhead = eval_->value >= 0;
    const bool atBottom = whiteAhead != flipped_;
    QRect textRect = atBottom ? QRect(r.left(), r.bottom() - 18, r.width(), 16)
                              : QRect(r.left(), r.top() + 2, r.width(), 16);
    p.setPen(whiteAhead ? Qt::black : white);
    p.drawText(textRect, Qt::AlignCenter, t);
}
