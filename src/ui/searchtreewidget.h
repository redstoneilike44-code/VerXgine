// "Search tree" panel: VerXhess's ShowTree output drawn live as a radial map.
// The root (the position on the board) sits in the middle; every ring outwards is
// one more ply, every circle a position, every line a move. Circle color = score
// for the engine (orange worse, grey even, cyan better), filled = exact score,
// ring = cut off early by alpha-beta, size = positions searched below it,
// yellow = the main line. Same look as VerXhess's tools/viewer.html.
#pragma once

#include "chess/position.h"
#include "uci/searchtree.h"

#include <QHash>
#include <QWidget>

class QTimer;

class SearchTreeWidget : public QWidget {
    Q_OBJECT
public:
    explicit SearchTreeWidget(QWidget *parent = nullptr);

    // `root` is the position the engine searches; `engine` its name for the labels.
    void setTree(const SearchTree &tree, const chess::Position &root, const QString &engine);
    void clear();

    bool hasTree() const { return !items_.empty(); }
    const SearchTree &tree() const { return tree_; }
    // The yellow main line in SAN, e.g. {"e4", "e5", "Nf3", "Nc6"} (for tests).
    QStringList mainLine() const;
    // Center of the circle for node `index` (for tests), in widget coordinates.
    QPointF nodeCenter(int index) const;
    int hoveredNode() const { return hover_; }

    QSize sizeHint() const override { return {540, 540}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    struct Item {
        QString key;           // path of UCI moves: identifies the same line across depths
        QString san;
        QString line;          // "1. e4 e5 2. Nf3", for the tooltip
        std::vector<int> kids; // best first, for the side that moves at this node
        int lines = 1;         // leaves below, for the slice width
        int score = 0;         // for the engine
        bool pv = false;
        double angle = 0, tx = 0, ty = 0, tr = 0;  // target position and radius
    };
    struct View { double x = 0, y = 0, r = 0, alpha = 0; };

    void layout();
    void animate();
    void paintEmpty(class QPainter &p);
    void paintTooltip(class QPainter &p);
    int nodeAt(const QPointF &pos) const;

    SearchTree tree_;
    chess::Position root_;
    QString engine_;
    std::vector<Item> items_;
    QHash<QString, View> view_;  // animated, so circles glide when the next depth arrives
    QTimer *timer_ = nullptr;
    int hover_ = -1;
    QPointF mouse_;
};
