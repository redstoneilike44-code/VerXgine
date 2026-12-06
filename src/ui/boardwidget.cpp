#include "ui/boardwidget.h"
#include "ui/theme.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QSvgRenderer>
#include <QPainterPath>
#include <QTimer>

#include <cmath>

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
    animTimer_ = new QTimer(this);
    animTimer_->setInterval(15);
    connect(animTimer_, &QTimer::timeout, this, [this] {
        if (anim_ && !frozen_ && animClock_.elapsed() >= anim_->durationMs) {
            anim_.reset();
            animTimer_->stop();
        }
        update();
    });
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
    // The same position again (the window refreshes often): keep the animation running.
    if (pos.fen() == pos_.fen()) {
        update();
        return;
    }
    // A new position ends any running animation at once (the next move may already be here),
    // and its arrows and marks: they were about the old one.
    anim_.reset();
    hint_ = Move();
    arrows_.clear();
    squareMarks_.clear();
    markStart_ = NoSquare;
    frozen_.reset();
    animTimer_->stop();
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

void BoardWidget::setAnimationsEnabled(bool on)
{
    animationsEnabled_ = on;
    if (!on) {
        anim_.reset();
        animTimer_->stop();
        update();
    }
}

void BoardWidget::freezeAnimation(double progress)
{
    frozen_ = std::clamp(progress, 0.0, 1.0);
    update();
}

void BoardWidget::animateMove(const Position &before, const Move &m, bool teleport, bool backwards)
{
    const bool dropped = !backwards && m.from == droppedFrom_ && m.to == droppedTo_;
    droppedFrom_ = droppedTo_ = NoSquare;
    const Piece moving = before.at(m.from);
    if (!animationsEnabled_ || dropped || m.isNull() || moving == NoPiece)
        return;
    Animation a;
    a.teleport = teleport;
    a.durationMs = teleport ? TeleportMs : SlideMs;
    // The piece as it was before the move: a promoting pawn slides as a pawn and
    // turns into its new piece when the animation ends. Backwards, it goes to -> from.
    a.slides.push_back({moving, backwards ? m.to : m.from, backwards ? m.from : m.to});
    a.hidden.push_back(backwards ? m.from : m.to);
    // Castling (a legal king move of two files): the rook comes along.
    if (!teleport && typeOf(moving) == King && std::abs(fileOf(m.to) - fileOf(m.from)) == 2) {
        const bool kingSide = fileOf(m.to) > fileOf(m.from);
        const Square rookFrom = makeSquare(kingSide ? 7 : 0, rankOf(m.from));
        const Square rookTo = makeSquare(kingSide ? 5 : 3, rankOf(m.from));
        a.slides.push_back({before.at(rookFrom), backwards ? rookTo : rookFrom, backwards ? rookFrom : rookTo});
        a.hidden.push_back(backwards ? rookFrom : rookTo);
    }
    // The captured piece: on the target square, or beside it for en passant.
    Square captured = m.to;
    if (!teleport && typeOf(moving) == Pawn && fileOf(m.from) != fileOf(m.to) && before.at(m.to) == NoPiece)
        captured = makeSquare(fileOf(m.to), rankOf(m.from));
    if (before.at(captured) != NoPiece && captured != m.from) {
        a.faded = before.at(captured);
        a.fadedSquare = captured;
        a.fadeIn = backwards;
        if (backwards)
            a.hidden.push_back(captured);  // fades in instead of standing there from the start
    }
    anim_ = a;
    frozen_.reset();
    animClock_.start();
    animTimer_->start();
    update();
}

QPointF BoardWidget::squareCenter(Square s) const
{
    return QRectF(squareRect(s)).center();
}

void BoardWidget::paintAnimation(QPainter &painter, int sq)
{
    const Animation &a = *anim_;
    const double t = frozen_ ? *frozen_ : std::min(1.0, animClock_.elapsed() / double(a.durationMs));
    auto ease = [](double x) { return 1 - std::pow(1 - x, 3); };  // fast start, soft landing
    auto drawPiece = [&](Piece p, QPointF center, double opacity) {
        painter.setOpacity(opacity);
        painter.drawPixmap(QPointF(center.x() - sq / 2.0, center.y() - sq / 2.0), piecePixmap(p, sq));
        painter.setOpacity(1);
    };

    // Captured piece: fades out under the arriving piece (or back in when going backwards).
    if (a.faded != NoPiece) {
        const double k = a.teleport ? std::min(1.0, t / 0.25) : t;
        drawPiece(a.faded, squareCenter(a.fadedSquare), a.fadeIn ? k : 1 - k);
    }

    if (!a.teleport) {
        for (const Slide &s : a.slides) {
            const QPointF from = squareCenter(s.from), to = squareCenter(s.to);
            drawPiece(s.piece, from + (to - from) * ease(t), 1);
        }
        return;
    }

    // Teleport: the flight takes the first quarter, then a ring bursts at the target.
    const Slide &s = a.slides.front();
    const QPointF from = squareCenter(s.from), to = squareCenter(s.to);
    const double flight = std::min(1.0, t / 0.25);
    const QPointF head = from + (to - from) * ease(flight);
    // The beam: bright yellow with a white core, fading after the landing.
    const double beamAlpha = t < 0.25 ? 1.0 : std::max(0.0, 1 - (t - 0.25) / 0.45);
    if (beamAlpha > 0) {
        QPen glow(QColor(theme::Yellow.red(), theme::Yellow.green(), theme::Yellow.blue(), int(170 * beamAlpha)), sq * 0.22,
                  Qt::SolidLine, Qt::RoundCap);
        painter.setPen(glow);
        painter.drawLine(from, head);
        painter.setPen(QPen(QColor(255, 255, 255, int(230 * beamAlpha)), sq * 0.07, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(from, head);
    }
    // Ghost copies along the path, fainter further back.
    if (t < 0.45)
        for (int g = 1; g <= 5; ++g) {
            const double back = std::max(0.0, flight - g * 0.07);
            const double fade = (t < 0.25 ? 1.0 : 1 - (t - 0.25) / 0.2) * (0.45 - g * 0.07);
            if (fade > 0)
                drawPiece(s.piece, from + (to - from) * ease(back), fade);
        }
    drawPiece(s.piece, head, 1);
    // The landing: a yellow ring with a white edge, growing and fading.
    if (t >= 0.25) {
        const double k = (t - 0.25) / 0.75;
        const double radius = sq * (0.35 + 0.9 * k);
        const int alpha = int(255 * (1 - k));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(theme::Yellow.red(), theme::Yellow.green(), theme::Yellow.blue(), alpha), sq * 0.12 * (1 - k) + 2));
        painter.drawEllipse(to, radius, radius);
        painter.setPen(QPen(QColor(255, 255, 255, alpha), 2));
        painter.drawEllipse(to, radius + sq * 0.06, radius + sq * 0.06);
    }
}

void BoardWidget::tryMove(Square from, Square to, bool dragged)
{
    // Remembered so the move does not slide in again from where it was picked up.
    if (dragged) {
        droppedFrom_ = from;
        droppedTo_ = to;
    } else {
        droppedFrom_ = droppedTo_ = NoSquare;
    }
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

QColor BoardWidget::markColor(MarkColor c)
{
    switch (c) {
    case MarkColor::Red: return theme::Red;
    case MarkColor::Yellow: return theme::Yellow;
    case MarkColor::Cyan: return theme::Cyan;
    default: return QColor("#2ee86a");  // bright green
    }
}

void BoardWidget::setHintMove(const Move &m)
{
    if (m.from == hint_.from && m.to == hint_.to)
        return;
    hint_ = m;
    update();
}

void BoardWidget::clearMarks()
{
    arrows_.clear();
    squareMarks_.clear();
    markStart_ = NoSquare;
    update();
}

void BoardWidget::toggleArrow(const Arrow &a)
{
    for (auto it = arrows_.begin(); it != arrows_.end(); ++it)
        if (it->from == a.from && it->to == a.to) {
            if (it->color == a.color)
                arrows_.erase(it);  // the same arrow again takes it away
            else
                it->color = a.color;
            return;
        }
    arrows_.push_back(a);
}

void BoardWidget::toggleSquareMark(const SquareMark &m)
{
    for (auto it = squareMarks_.begin(); it != squareMarks_.end(); ++it)
        if (it->square == m.square) {
            if (it->color == m.color)
                squareMarks_.erase(it);
            else
                it->color = m.color;
            return;
        }
    squareMarks_.push_back(m);
}

void BoardWidget::paintArrow(QPainter &painter, QPointF from, QPointF to, const QColor &color, int sq)
{
    const QLineF line(from, to);
    if (line.length() < 1)
        return;
    // Shaft and head as one outline, so the black edge goes all around it.
    const double shaft = sq * 0.17, head = sq * 0.42, headLength = sq * 0.42;
    const double len = line.length() - sq * 0.12;  // stop just short of the target's center
    QPainterPath path;
    path.moveTo(0, -shaft / 2);
    path.lineTo(len - headLength, -shaft / 2);
    path.lineTo(len - headLength, -head / 2);
    path.lineTo(len, 0);
    path.lineTo(len - headLength, head / 2);
    path.lineTo(len - headLength, shaft / 2);
    path.lineTo(0, shaft / 2);
    path.closeSubpath();
    painter.save();
    painter.translate(from);
    painter.rotate(-line.angle());
    QColor fill = color;
    fill.setAlpha(205);
    painter.setPen(QPen(QColor(0, 0, 0, 170), 1.5));
    painter.setBrush(fill);
    painter.drawPath(path);
    painter.restore();
}

void BoardWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::RightButton) {
        clearSelection();
        promoting_ = false;
        markStart_ = squareAt(e->position().toPoint());
        markPos_ = e->position().toPoint();
        const auto mods = e->modifiers();
        markDrawColor_ = mods & Qt::ShiftModifier     ? MarkColor::Red
                         : mods & Qt::ControlModifier ? MarkColor::Yellow
                         : mods & Qt::AltModifier     ? MarkColor::Cyan
                                                      : MarkColor::Green;
        update();
        return;
    }
    if (e->button() != Qt::LeftButton) {
        clearSelection();
        promoting_ = false;
        update();
        return;
    }
    // A left click wipes the arrows and marks, as on Lichess.
    if (!arrows_.empty() || !squareMarks_.empty())
        clearMarks();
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
    if (markStart_ != NoSquare && (e->buttons() & Qt::RightButton)) {
        markPos_ = e->position().toPoint();  // preview of the arrow being drawn
        update();
        return;
    }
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
    if (e->button() == Qt::RightButton) {
        const Square from = markStart_, to = squareAt(e->position().toPoint());
        markStart_ = NoSquare;
        if (from != NoSquare && to == from)
            toggleSquareMark({from, markDrawColor_});
        else if (from != NoSquare && to != NoSquare)
            toggleArrow({from, to, markDrawColor_});
        update();
        return;
    }
    if (e->button() != Qt::LeftButton || pressSquare_ == NoSquare)
        return;
    const Square from = pressSquare_;
    pressSquare_ = NoSquare;
    hover_ = NoSquare;

    if (dragging_) {
        dragging_ = false;
        Square to = squareAt(e->position().toPoint());
        if (to != NoSquare && isTarget(from, to))
            tryMove(from, to, true);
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
        if (anim_ && std::find(anim_->hidden.begin(), anim_->hidden.end(), s) != anim_->hidden.end())
            continue;  // drawn moving, in paintAnimation()
        painter.drawPixmap(squareRect(s).topLeft(), piecePixmap(p, sq));
    }
    if (anim_)
        paintAnimation(painter, sq);

    // Square marks: a ring inside the square, so the piece stays visible.
    for (const SquareMark &m : squareMarks_) {
        const QRectF r = QRectF(squareRect(m.square)).adjusted(sq * 0.06, sq * 0.06, -sq * 0.06, -sq * 0.06);
        QColor c = markColor(m.color);
        c.setAlpha(220);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 150), sq * 0.1 + 2));
        painter.drawEllipse(r);
        painter.setPen(QPen(c, sq * 0.1));
        painter.drawEllipse(r);
    }
    // Arrows on top of the pieces: the engine's hint, the user's own, then the one being drawn.
    if (!hint_.isNull() && hint_.from != hint_.to)
        paintArrow(painter, squareCenter(hint_.from), squareCenter(hint_.to), theme::Orange, sq);
    for (const Arrow &a : arrows_)
        paintArrow(painter, squareCenter(a.from), squareCenter(a.to), markColor(a.color), sq);
    if (markStart_ != NoSquare) {
        const Square over = squareAt(markPos_);
        if (over != NoSquare && over != markStart_)
            paintArrow(painter, squareCenter(markStart_), squareCenter(over), markColor(markDrawColor_), sq);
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
