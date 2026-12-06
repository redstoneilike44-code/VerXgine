// Draws the board and lets the user pick moves by clicking or dragging.
// It never decides legality itself: the owner passes in the moves allowed.
#pragma once

#include "chess/position.h"
#include "ui/boardtheme.h"
#include "ui/pieceset.h"

#include <QHash>
#include <QImage>
#include <QElapsedTimer>
#include <QPixmap>
#include <QWidget>

#include <optional>
#include <vector>

class QSvgRenderer;
class QTimer;

class BoardWidget : public QWidget {
    Q_OBJECT
public:
    // Arrows and square marks drawn with the right mouse button, as on Lichess.
    // Colors by modifier: none = green, Shift = red, Ctrl = yellow, Alt = cyan.
    enum class MarkColor { Green, Red, Yellow, Cyan };
    struct Arrow {
        chess::Square from, to;
        MarkColor color;
    };
    struct SquareMark {
        chess::Square square;
        MarkColor color;
    };
    static QColor markColor(MarkColor c);

    explicit BoardWidget(QWidget *parent = nullptr);

    void setPosition(const chess::Position &pos);
    const chess::Position &position() const { return pos_; }

    // Moves the user may choose from; empty makes the board read-only.
    void setAllowedMoves(const std::vector<chess::Move> &moves);
    void setLastMove(const chess::Move &m);
    // Anarchy mode: the side to move may drop any of its pieces on any other
    // square. Legal moves (the allowed list) still get their cyan dots.
    void setFreeMoves(bool free);
    // Blinks the two squares of a move in red, to make an illegal move impossible to miss.
    void flashMove(const chess::Move &m);

    void setPieceSet(const PieceSet &set);
    const PieceSet &pieceSet() const { return pieceSet_; }
    void setBoardTheme(const BoardTheme &theme);
    const BoardTheme &boardTheme() const { return boardTheme_; }

    // Animates the move that led from `before` to the position set with setPosition():
    // the piece slides (a castling rook too; a captured piece fades out). `teleport`
    // (anarchy moves the rules forbid): the piece shoots across with a trail and a
    // beam, and a ring bursts where it lands. `backwards`: the position went back to
    // `before` (browsing), the move slides back and its capture fades in again.
    // A move the user just dragged is not animated: the piece is already there.
    void animateMove(const chess::Position &before, const chess::Move &m, bool teleport, bool backwards = false);
    bool isAnimating() const { return anim_.has_value(); }
    bool isTeleporting() const { return anim_ && anim_->teleport; }
    void setAnimationsEnabled(bool on);
    bool animationsEnabled() const { return animationsEnabled_; }
    // Tests and screenshots: draw the running animation at this progress (0..1) and hold it there.
    void freezeAnimation(double progress);

    static constexpr int SlideMs = 180;
    static constexpr int TeleportMs = 480;

    const std::vector<Arrow> &arrows() const { return arrows_; }
    const std::vector<SquareMark> &squareMarks() const { return squareMarks_; }
    void clearMarks();
    // The engine's best move in analysis mode: an orange arrow under the user's own.
    // Cleared by a new position.
    void setHintMove(const chess::Move &m);
    const chess::Move &hintMove() const { return hint_; }

    bool isFlipped() const { return flipped_; }
    void setFlipped(bool flipped);
    void flip() { setFlipped(!flipped_); }

    QSize sizeHint() const override { return {640, 640}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w; }

signals:
    void moveChosen(const chess::Move &m);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QRect boardRect() const;
    QRect squareRect(chess::Square s) const;
    chess::Square squareAt(const QPoint &p) const;
    const QPixmap &piecePixmap(chess::Piece p, int size);

    bool canSelect(chess::Square s) const;
    bool isTarget(chess::Square from, chess::Square to) const;
    void tryMove(chess::Square from, chess::Square to, bool dragged = false);
    void clearSelection();

    // Promotion picker: four squares stacked from the promotion square toward the center.
    QRect promotionRect(int index) const;
    void paintPromotionPicker(QPainter &p, int sq);
    void paintAnimation(QPainter &p, int sq);
    void paintArrow(QPainter &p, QPointF from, QPointF to, const QColor &color, int sq);
    void toggleArrow(const Arrow &a);
    void toggleSquareMark(const SquareMark &m);
    QPointF squareCenter(chess::Square s) const;
    static constexpr chess::PieceType PromotionOrder[4] = {chess::Queen, chess::Knight, chess::Rook,
                                                           chess::Bishop};

    chess::Position pos_;
    std::vector<chess::Move> allowed_;
    chess::Move lastMove_;
    bool flipped_ = false;
    bool freeMoves_ = false;
    chess::Move flashMove_;
    int flashTicks_ = 0;  // remaining on/off phases; odd = red shown
    QTimer *flashTimer_ = nullptr;

    // A running move animation. Pieces in `hidden` are not drawn from pos_ while it runs.
    struct Slide {
        chess::Piece piece;
        chess::Square from, to;
    };
    struct Animation {
        std::vector<Slide> slides;
        chess::Piece faded = chess::NoPiece;  // captured piece: fades out (or in when backwards)
        chess::Square fadedSquare = chess::NoSquare;
        bool fadeIn = false;
        bool teleport = false;
        int durationMs = SlideMs;
        std::vector<chess::Square> hidden;
    };
    std::optional<Animation> anim_;
    QElapsedTimer animClock_;
    std::optional<double> frozen_;
    QTimer *animTimer_ = nullptr;
    bool animationsEnabled_ = true;
    chess::Square droppedFrom_ = chess::NoSquare, droppedTo_ = chess::NoSquare;  // last drag-and-drop

    chess::Move hint_;
    std::vector<Arrow> arrows_;
    std::vector<SquareMark> squareMarks_;
    chess::Square markStart_ = chess::NoSquare;  // right button held since this square
    MarkColor markDrawColor_ = MarkColor::Green;
    QPoint markPos_;

    chess::Square selected_ = chess::NoSquare;
    bool wasSelectedOnPress_ = false;
    chess::Square pressSquare_ = chess::NoSquare;
    QPoint pressPos_;
    QPoint dragPos_;
    bool dragging_ = false;
    chess::Square hover_ = chess::NoSquare;

    bool promoting_ = false;
    chess::Move promotionMove_;  // from/to of the pending promotion

    PieceSet pieceSet_;
    BoardTheme boardTheme_;
    QHash<int, QSvgRenderer *> renderers_;  // SVG pieces
    QHash<int, QImage> images_;             // PNG pieces
    // Rasterizing SVG on every paint is slow; cache one pixmap per piece at the current size.
    QHash<int, QPixmap> pixmapCache_;
    int cacheSize_ = 0;
};
