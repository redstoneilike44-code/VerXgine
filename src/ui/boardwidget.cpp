#include "ui/boardwidget.h"
#include "ui/theme.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QSvgRenderer>
#include <QTimer>

using namespace chess;

namespace {

QColor withAlpha(QColor c, int alpha)
{
    c.setAlpha(alpha);
    return c;
}

// A bright frame with a thin black edge: bright colors alone vanish on the
// light grey squares, the black edge keeps them visible on every square.
void drawFrame(QPainter &p, const QRect &r, const QColor &color, int width)
{
    p.save();
    p.setBrush(Qt::NoBrush);
    QRectF outer = QRectF(r).adjusted(width / 2.0, width / 2.0, -width / 2.0, -width / 2.0);
    p.setPen(QPen(color, width));
    p.drawRect(outer);
    p.setPen(QPen(Qt::black, 1));
    p.drawRect(QRectF(r).adjusted(width + 0.5, width + 0.5, -width - 0.5, -width - 0.5));
    p.restore();
}

} // namespace

BoardWidget::BoardWidget(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(64, 64);
    setPieceSet(PieceSet::byId(PieceSet::DefaultId));
    boardTheme_ = BoardTheme::byId(BoardTheme::DefaultId);
    flashTimer_ = new QTimer(this);
    flashTimer_->setInterval(170);
    connect(flashTimer_, &QTimer::timeout, this, [this] {
        if (--flashTicks_ <= 0)
            flashTimer_->stop();
        update();
    });
}

void BoardWidget::setFreeMoves(bool free)
{
    freeMoves_ = free;
    if (selected_ != NoSquare && !canSelect(selected_))
        clearSelection();
    update();
}

void BoardWidget::flashMove(const Move &m)
{
    flashMove_ = m;
    flashTicks_ = 7;  // red, off, red, off, red, off, red: about 1.2 s
    flashTimer_->start();
    update();
}

void BoardWidget::setPosition(const Position &pos)
{
    pos_ = pos;
    clearSelection();
    promoting_ = false;
    update();
}

void BoardWidget::setAllowedMoves(const std::vector<Move> &moves)
{
    allowed_ = moves;
    if (selected_ != NoSquare && !canSelect(selected_))
        clearSelection();
    if (allowed_.empty())
        promoting_ = false;
    update();
}

void BoardWidget::setLastMove(const Move &m)
{
    lastMove_ = m;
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

Square BoardWidget::squareAt(const QPoint &p) const
{
    QRect b = boardRect();
    if (!b.contains(p) || b.width() < 8)
        return NoSquare;
    int sq = b.width() / 8;
    int col = (p.x() - b.left()) / sq, row = (p.y() - b.top()) / sq;
    if (col > 7 || row > 7)
        return NoSquare;
    return flipped_ ? makeSquare(7 - col, row) : makeSquare(col, 7 - row);
}

void BoardWidget::setPieceSet(const PieceSet &set)
{
    qDeleteAll(renderers_);
    renderers_.clear();
    images_.clear();
    pieceSet_ = set;
    for (Color c : {White, Black})
        for (PieceType t : {Pawn, Knight, Bishop, Rook, Queen, King}) {
            const Piece p = makePiece(c, t);
            const QString file = set.file(p);
            if (file.endsWith(".svg", Qt::CaseInsensitive))
                renderers_.insert(p, new QSvgRenderer(file, this));
            else
                images_.insert(p, QImage(file));
        }
    pixmapCache_.clear();
    cacheSize_ = 0;
    update();
}

void BoardWidget::setBoardTheme(const BoardTheme &theme)
{
    boardTheme_ = theme;
    update();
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
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        // Keep the piece's own proportions, centered: own sets are not always square.
        auto fit = [px](QSizeF s) {
            if (s.isEmpty())
                return QRectF(0, 0, px, px);
            s.scale(px, px, Qt::KeepAspectRatio);
            return QRectF((px - s.width()) / 2, (px - s.height()) / 2, s.width(), s.height());
        };
        if (QSvgRenderer *r = renderers_.value(p)) {
            r->setAspectRatioMode(Qt::KeepAspectRatio);
            r->render(&painter, fit(r->viewBoxF().size()));
        } else if (const QImage img = images_.value(p); !img.isNull()) {
            painter.drawImage(fit(img.size()), img);
        }
        pm.setDevicePixelRatio(dpr);
        it = pixmapCache_.insert(p, pm);
    }
    return *it;
}

bool BoardWidget::canSelect(Square s) const
{
    if (freeMoves_) {
        Piece p = pos_.at(s);
        return p != NoPiece && colorOf(p) == pos_.sideToMove();
    }
    for (const Move &m : allowed_)
        if (m.from == s)
            return true;
    return false;
}

bool BoardWidget::isTarget(Square from, Square to) const
{
    if (freeMoves_)
        return from != to && canSelect(from);
    for (const Move &m : allowed_)
        if (m.from == from && m.to == to)
            return true;
    return false;
}

void BoardWidget::clearSelection()
{
    selected_ = NoSquare;
    pressSquare_ = NoSquare;
    dragging_ = false;
    hover_ = NoSquare;
}

void BoardWidget::tryMove(Square from, Square to)
{
    std::vector<Move> matches;
    for (const Move &m : allowed_)
        if (m.from == from && m.to == to)
            matches.push_back(m);
    clearSelection();
    if (matches.empty() && freeMoves_) {
        emit moveChosen(Move{from, to, NoType});  // anarchy: whatever the rules say
    } else if (matches.size() == 1) {
        emit moveChosen(matches.front());
    } else if (matches.size() > 1) {
        // Several moves share from/to only for promotions: let the user pick the piece.
        promoting_ = true;
        promotionMove_ = {from, to, NoType};
    }
    update();
}

QRect BoardWidget::promotionRect(int index) const
{
    // Stack toward the middle of the board, whichever way it is flipped.
    QRect first = squareRect(promotionMove_.to);
    int sq = first.height();
    bool goesDown = first.center().y() < boardRect().center().y();
    return first.translated(0, (goesDown ? 1 : -1) * index * sq);
}

void BoardWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) {
        clearSelection();
        promoting_ = false;
        update();
        return;
    }
    const QPoint pos = e->position().toPoint();

    if (promoting_) {
        promoting_ = false;
        for (int i = 0; i < 4; ++i)
            if (promotionRect(i).contains(pos)) {
                Move m = promotionMove_;
                m.promotion = PromotionOrder[i];
                emit moveChosen(m);
                break;
            }
        update();  // a click outside the picker cancels the promotion
        return;
    }

    Square s = squareAt(pos);
    if (selected_ != NoSquare && s != NoSquare && isTarget(selected_, s)) {
        tryMove(selected_, s);
        return;
    }
    if (s != NoSquare && canSelect(s)) {
        wasSelectedOnPress_ = selected_ == s;
        selected_ = s;
        pressSquare_ = s;
        pressPos_ = pos;
        dragPos_ = pos;
    } else {
        clearSelection();
    }
    update();
}

void BoardWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (pressSquare_ == NoSquare || !(e->buttons() & Qt::LeftButton))
        return;
    dragPos_ = e->position().toPoint();
    if (!dragging_ && (dragPos_ - pressPos_).manhattanLength() >= QApplication::startDragDistance())
        dragging_ = true;
    if (dragging_) {
        hover_ = squareAt(dragPos_);
        update();
    }
}

void BoardWidget::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || pressSquare_ == NoSquare)
        return;
    const Square from = pressSquare_;
    pressSquare_ = NoSquare;
    hover_ = NoSquare;

    if (dragging_) {
        dragging_ = false;
        Square to = squareAt(e->position().toPoint());
        if (to != NoSquare && isTarget(from, to))
            tryMove(from, to);
        else if (to != from)
            clearSelection();  // dropped somewhere illegal: the piece snaps back
    } else if (wasSelectedOnPress_) {
        clearSelection();  // clicking the selected piece again deselects it
    }
    update();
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

    const int frame = qMax(3, sq / 14);
    Square checkSquare = pos_.inCheck() ? pos_.kingSquare(pos_.sideToMove()) : NoSquare;

    // Squares, highlights and coordinates.
    for (Square s = 0; s < 64; ++s) {
        QRect r = squareRect(s);
        bool light = (fileOf(s) + rankOf(s)) % 2 == 1;
        painter.fillRect(r, light ? boardTheme_.light : boardTheme_.dark);

        if (!lastMove_.isNull() && (s == lastMove_.from || s == lastMove_.to))
            painter.fillRect(r, theme::LastMove);
        if (s == selected_) {
            painter.fillRect(r, withAlpha(theme::Orange, 110));
        }
        // Check is drawn over the selection tint: the red must win even on a selected king.
        if (s == checkSquare) {
            QRadialGradient g(QRectF(r).center(), sq * 0.6);
            g.setColorAt(0.0, theme::Red);
            g.setColorAt(0.55, withAlpha(theme::Red, 200));
            g.setColorAt(1.0, withAlpha(theme::Red, 0));
            painter.fillRect(r, g);
        }
        if (s == selected_)
            drawFrame(painter, r, theme::Orange, frame);
        if (dragging_ && s == hover_ && isTarget(selected_, s)) {
            // In anarchy mode a drop target outside the rules is framed red: allowed, but illegal.
            bool legal = false;
            for (const Move &m : allowed_)
                legal |= m.from == selected_ && m.to == s;
            drawFrame(painter, r, legal ? theme::Cyan : theme::Red, frame);
        }
        if (flashTicks_ % 2 == 1 && !flashMove_.isNull() && (s == flashMove_.from || s == flashMove_.to)) {
            painter.fillRect(r, withAlpha(theme::Red, 150));
            drawFrame(painter, r, theme::Red, frame);
        }

        // Coordinates sit inside the edge squares in the opposite square color, so they never clash.
        painter.setPen(light ? boardTheme_.dark.darker(130) : boardTheme_.light);
        int pad = qMax(2, sq / 20);
        if (rankOf(s) == (flipped_ ? 7 : 0))
            painter.drawText(r.adjusted(pad, pad, -pad, -pad), Qt::AlignRight | Qt::AlignBottom,
                             QString(QChar('a' + fileOf(s))));
        if (fileOf(s) == (flipped_ ? 7 : 0))
            painter.drawText(r.adjusted(pad, pad, -pad, -pad), Qt::AlignLeft | Qt::AlignTop,
                             QString(QChar('1' + rankOf(s))));
    }

    // Pieces; the dragged one is drawn last, under the cursor.
    for (Square s = 0; s < 64; ++s) {
        Piece p = pos_.at(s);
        if (p == NoPiece || (dragging_ && s == selected_))
            continue;
        painter.drawPixmap(squareRect(s).topLeft(), piecePixmap(p, sq));
    }

    // Legal move markers: a dot on empty squares, a ring around capturable pieces.
    if (selected_ != NoSquare) {
        for (const Move &m : allowed_) {
            // The four promotion moves share one square: draw its marker once.
            if (m.from != selected_ || (m.promotion != NoType && m.promotion != Queen))
                continue;
            QRectF r = squareRect(m.to);
            painter.setPen(QPen(Qt::black, qMax(1.5, sq / 40.0)));
            if (pos_.at(m.to) == NoPiece) {
                painter.setBrush(theme::Cyan);
                qreal rad = sq * 0.16;
                painter.drawEllipse(r.center(), rad, rad);
            } else {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(theme::Cyan, sq * 0.08));
                qreal rad = sq * 0.44;
                painter.drawEllipse(r.center(), rad, rad);
                painter.setPen(QPen(Qt::black, 1.5));
                painter.drawEllipse(r.center(), rad - sq * 0.04, rad - sq * 0.04);
            }
        }
        painter.setBrush(Qt::NoBrush);
    }

    if (dragging_ && selected_ != NoSquare && pos_.at(selected_) != NoPiece)
        painter.drawPixmap(dragPos_ - QPoint(sq / 2, sq / 2), piecePixmap(pos_.at(selected_), sq));

    if (promoting_)
        paintPromotionPicker(painter, sq);
}

void BoardWidget::paintPromotionPicker(QPainter &painter, int sq)
{
    // Light dimming only: heavier dimming makes white pieces look black.
    painter.fillRect(boardRect(), QColor(0, 0, 0, 70));
    const Color side = colorOf(pos_.at(promotionMove_.from));
    for (int i = 0; i < 4; ++i) {
        QRect r = promotionRect(i);
        painter.fillRect(r, boardTheme_.light);
        drawFrame(painter, r, theme::Orange, qMax(2, sq / 20));
        painter.drawPixmap(r.topLeft(), piecePixmap(makePiece(side, PromotionOrder[i]), sq));
    }
}
