// Draws the board and pieces; scales with its size. Input handling comes in milestone 3.
#pragma once

#include "chess/position.h"

#include <QHash>
#include <QPixmap>
#include <QWidget>

class QSvgRenderer;

class BoardWidget : public QWidget {
    Q_OBJECT
public:
    explicit BoardWidget(QWidget *parent = nullptr);

    void setPosition(const chess::Position &pos);
    const chess::Position &position() const { return pos_; }

    bool isFlipped() const { return flipped_; }
    void setFlipped(bool flipped);
    void flip() { setFlipped(!flipped_); }

    QSize sizeHint() const override { return {640, 640}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w; }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    QRect boardRect() const;
    QRect squareRect(chess::Square s) const;
    const QPixmap &piecePixmap(chess::Piece p, int size);

    chess::Position pos_;
    bool flipped_ = false;
    QHash<int, QSvgRenderer *> renderers_;
    // Rasterizing SVG on every paint is slow; cache one pixmap per piece at the current size.
    QHash<int, QPixmap> pixmapCache_;
    int cacheSize_ = 0;
};
