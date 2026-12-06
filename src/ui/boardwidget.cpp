#include "ui/boardwidget.h"
#include "ui/theme.h"

#include <QPainter>
#include <QSvgRenderer>

using namespace chess;

namespace {

QString pieceResource(Piece p)
{
    static const char *names = "?PNBRQK";
    return QStringLiteral(":/resources/pieces/%1%2.svg")
        .arg(colorOf(p) == White ? 'w' : 'b')
        .arg(QChar(names[typeOf(p)]));
}

} // namespace

BoardWidget::BoardWidget(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(240, 240);
    for (Color c : {White, Black})
        for (PieceType t : {Pawn, Knight, Bishop, Rook, Queen, King}) {
            Piece p = makePiece(c, t);
            renderers_.insert(p, new QSvgRenderer(pieceResource(p), this));
        }
}

void BoardWidget::setPosition(const Position &pos)
{
    pos_ = pos;
    update();
}

void BoardWidget::setFlipped(bool flipped)
{
    flipped_ = flipped;
    update();
}

QRect BoardWidget::boardRect() const
{
    // Largest square that fits, rounded to a multiple of 8 so every square has the same size.
    int side = (qMin(width(), height()) / 8) * 8;
    return QRect((width() - side) / 2, (height() - side) / 2, side, side);
}

QRect BoardWidget::squareRect(Square s) const
{
    QRect b = boardRect();
    int sq = b.width() / 8;
    int col = flipped_ ? 7 - fileOf(s) : fileOf(s);
    int row = flipped_ ? rankOf(s) : 7 - rankOf(s);
    return QRect(b.left() + col * sq, b.top() + row * sq, sq, sq);
}

const QPixmap &BoardWidget::piecePixmap(Piece p, int size)
{
    qreal dpr = devicePixelRatioF();
    int px = int(size * dpr);
    if (px != cacheSize_) {
        pixmapCache_.clear();
        cacheSize_ = px;
    }
    auto it = pixmapCache_.find(p);
    if (it == pixmapCache_.end()) {
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter painter(&pm);
        painter.setRenderHint(QPainter::Antialiasing);
        renderers_.value(p)->render(&painter);
        pm.setDevicePixelRatio(dpr);
        it = pixmapCache_.insert(p, pm);
    }
    return *it;
}

void BoardWidget::resizeEvent(QResizeEvent *)
{
    update();
}

void BoardWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const int sq = boardRect().width() / 8;
    if (sq <= 0)
        return;

    QFont coordFont = font();
    coordFont.setPixelSize(qMax(9, sq / 6));
    coordFont.setBold(true);
    painter.setFont(coordFont);

    for (Square s = 0; s < 64; ++s) {
        QRect r = squareRect(s);
        bool light = (fileOf(s) + rankOf(s)) % 2 == 1;
        painter.fillRect(r, light ? theme::LightSquare : theme::DarkSquare);

        // Coordinates sit inside the edge squares in the opposite square color, so they never clash.
        painter.setPen(light ? theme::DarkSquare : theme::LightSquare);
        int pad = qMax(2, sq / 20);
        bool bottomRow = rankOf(s) == (flipped_ ? 7 : 0);
        bool leftCol = fileOf(s) == (flipped_ ? 7 : 0);
        if (bottomRow)
            painter.drawText(r.adjusted(pad, pad, -pad, -pad), Qt::AlignRight | Qt::AlignBottom,
                             QString(QChar('a' + fileOf(s))));
        if (leftCol)
            painter.drawText(r.adjusted(pad, pad, -pad, -pad), Qt::AlignLeft | Qt::AlignTop,
                             QString(QChar('1' + rankOf(s))));

        Piece p = pos_.at(s);
        if (p != NoPiece)
            painter.drawPixmap(r.topLeft(), piecePixmap(p, sq));
    }
}
