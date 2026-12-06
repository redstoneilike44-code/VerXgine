#include "ui/searchtreewidget.h"
#include "chess/san.h"
#include "ui/theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include <algorithm>
#include <cmath>

using namespace chess;

namespace {

constexpr double Rings[] = {0, 0.26, 0.5, 0.72, 0.92};  // radius of each ply, as a share of the panel
constexpr int MaxRing = 4;

// Orange (worse for the engine) -> light grey (even) -> cyan (better); saturates at 1.5 pawns.
// Bright on both ends and never blue/violet, so it reads well for colorblind eyes.
QColor scoreColor(int score)
{
    const double t = (std::clamp(score, -150, 150) + 150) / 300.0;
    auto mix = [](QColor a, QColor b, double k) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * k, a.greenF() + (b.greenF() - a.greenF()) * k,
                                a.blueF() + (b.blueF() - a.blueF()) * k);
    };
    const QColor orange(255, 140, 40), grey(235, 235, 235), cyan(40, 225, 255);
    return t < 0.5 ? mix(orange, grey, t * 2) : mix(grey, cyan, (t - 0.5) * 2);
}

QString scoreText(int score, const QString &engine)
{
    if (std::abs(score) > SearchTree::MateLimit)
        return score > 0 ? "forced mate for " + engine : "forced mate against " + engine;
    return QString::asprintf("%+.2f", score / 100.0) + " for " + engine;
}

// Text with a dark outline, so labels stay readable on top of lines and circles.
QRectF labelRect(const QFont &font, const QPointF &center, const QString &text)
{
    const QFontMetricsF fm(font);
    const double w = fm.horizontalAdvance(text), h = fm.ascent() + fm.descent();
    return {center.x() - w / 2, center.y() - h / 2, w, h};
}

void outlinedText(QPainter &p, const QPointF &center, const QString &text, const QColor &color)
{
    const QFontMetricsF fm(p.font());
    const QPointF at(center.x() - fm.horizontalAdvance(text) / 2, center.y() + (fm.ascent() - fm.descent()) / 2);
    QPainterPath path;
    path.addText(at, p.font(), text);
    p.setPen(QPen(theme::Background, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawPath(path);
}

} // namespace

SearchTreeWidget::SearchTreeWidget(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(240, 240);
    timer_ = new QTimer(this);
    timer_->setInterval(16);
    connect(timer_, &QTimer::timeout, this, &SearchTreeWidget::animate);
}

void SearchTreeWidget::clear()
{
    tree_ = SearchTree();
    items_.clear();
    view_.clear();
    hover_ = -1;
    timer_->stop();
    update();
}

void SearchTreeWidget::setTree(const SearchTree &tree, const Position &root, const QString &engine)
{
    // A new root (the next move) starts from scratch; a deeper tree of the same
    // root keeps the circles that are still there, so they glide instead of jumping.
    if (root.fen() != root_.fen() || engine != engine_)
        view_.clear();
    tree_ = tree;
    root_ = root;
    engine_ = engine;
    const int n = int(tree.nodes.size());
    items_.assign(n, Item());
    std::vector<Position> positions(n);
    std::vector<bool> playable(n, true);  // false once a move does not fit the board (anarchy)
    positions[0] = root;
    std::vector<QString> sanLine(n);

    for (int i = 0; i < n; ++i) {
        const SearchTree::Node &node = tree.nodes[i];
        Item &it = items_[i];
        it.score = tree.engineScore(i);
        if (i == 0) {
            it.score = tree.score;
            continue;
        }
        const int p = node.parent;
        items_[p].kids.push_back(i);
        it.key = items_[p].key + '/' + node.move;
        it.san = node.move;
        positions[i] = positions[p];
        playable[i] = playable[p];
        const Move m = Move::fromUci(node.move.toStdString());
        if (playable[i] && !m.isNull() && positions[p].isLegal(m)) {
            it.san = QString::fromStdString(toSan(positions[p], m));
            positions[i].makeMove(m);
        } else {
            playable[i] = false;
        }
        // "1. e4 e5 2. Nf3" from the root's move number and side.
        const Position &before = positions[p];
        QString prefix;
        if (before.sideToMove() == White && playable[p])
            prefix = QString::number(before.fullmoveNumber()) + ". ";
        else if (node.ply == 1)
            prefix = QString::number(before.fullmoveNumber()) + "... ";
        it.line = (items_[p].line.isEmpty() ? QString() : items_[p].line + ' ') + prefix + it.san;
    }
    // Leaves below each node: children always come after their parent.
    for (int i = n - 1; i >= 0; --i) {
        Item &it = items_[i];
        if (!it.kids.empty()) {
            it.lines = 0;
            for (int k : it.kids)
                it.lines += items_[k].lines;
        }
    }
    // Best move first, for the side that moves at this node: the engine on even plies.
    for (int i = 0; i < n; ++i) {
        const int good = tree.nodes[i].ply % 2 == 0 ? 1 : -1;
        std::stable_sort(items_[i].kids.begin(), items_[i].kids.end(), [&](int a, int b) {
            if (items_[a].score != items_[b].score)
                return (items_[a].score - items_[b].score) * good > 0;
            return tree.nodes[a].bound < tree.nodes[b].bound;
        });
    }
    for (int i = 0;; i = items_[i].kids.front()) {
        items_[i].pv = true;
        if (items_[i].kids.empty())
            break;
    }
    if (hover_ >= n)
        hover_ = -1;
    layout();
    timer_->start();
    update();
}

QStringList SearchTreeWidget::mainLine() const
{
    QStringList line;
    for (int i = 0; !items_.empty() && !items_[i].kids.empty();) {
        i = items_[i].kids.front();
        line << items_[i].san;
    }
    return line;
}

QPointF SearchTreeWidget::nodeCenter(int index) const
{
    if (index < 0 || index >= int(items_.size()))
        return {};
    const View v = view_.value(items_[index].key);
    return {v.x, v.y};
}

void SearchTreeWidget::resizeEvent(QResizeEvent *)
{
    if (!items_.empty()) {
        layout();
        timer_->start();
    }
}

void SearchTreeWidget::layout()
{
    const double cx = width() / 2.0, cy = height() / 2.0;
    const double R = std::max(80.0, std::min(width(), height()) / 2.0 - 40);
    // Each node gets a slice of the circle; lines that got more attention get wider slices.
    auto place = [&](auto &&self, int i, double a0, double a1) -> void {
        Item &it = items_[i];
        const int ply = std::min(tree_.nodes[i].ply, MaxRing);
        it.angle = (a0 + a1) / 2;
        it.tx = i == 0 ? cx : cx + std::cos(it.angle) * R * Rings[ply];
        it.ty = i == 0 ? cy : cy + std::sin(it.angle) * R * Rings[ply];
        it.tr = i == 0 ? 20 : 2.5 + 2.1 * std::log10(tree_.nodes[i].visits + 1.0);
        if (it.kids.empty())
            return;
        auto weight = [&](int k) { return (i == 0 ? 1 : 0) + std::sqrt(double(items_[k].lines)); };
        double total = 0;
        for (int k : it.kids)
            total += weight(k);
        double a = a0;
        for (int k : it.kids) {
            const double span = (a1 - a0) * weight(k) / total;
            self(self, k, a, a + span);
            a += span;
        }
    };
    place(place, 0, -M_PI / 2, 1.5 * M_PI);

    // New circles grow out of their parent's current spot.
    QHash<QString, View> next;
    for (size_t i = 0; i < items_.size(); ++i) {
        const Item &it = items_[i];
        auto old = view_.constFind(it.key);
        if (old != view_.cend()) {
            next.insert(it.key, *old);
            continue;
        }
        View v;
        const int parent = tree_.nodes[i].parent;
        const View pv = parent >= 0 ? next.value(items_[parent].key) : View{cx, cy, 0, 0};
        v.x = pv.x;
        v.y = pv.y;
        next.insert(it.key, v);
    }
    view_ = next;
}

void SearchTreeWidget::animate()
{
    bool moving = false;
    for (const Item &it : items_) {
        View &v = view_[it.key];
        const double dx = it.tx - v.x, dy = it.ty - v.y, dr = it.tr - v.r, da = 1 - v.alpha;
        v.x += dx * 0.2;
        v.y += dy * 0.2;
        v.r += dr * 0.2;
        v.alpha += da * 0.15;
        moving |= std::abs(dx) > 0.2 || std::abs(dy) > 0.2 || std::abs(dr) > 0.05 || da > 0.01;
    }
    if (!moving) {
        for (const Item &it : items_) {  // snap to the end, then rest
            View &v = view_[it.key];
            v = {it.tx, it.ty, it.tr, 1};
        }
        timer_->stop();
    }
    update();
}

void SearchTreeWidget::paintEmpty(QPainter &p)
{
    p.setPen(theme::TextDim);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 1.1);
    p.setFont(f);
    p.drawText(rect().adjusted(20, 20, -20, -20), Qt::AlignCenter | Qt::TextWordWrap,
               "VerXhess's search tree appears here while it thinks.\n"
               "Each circle is a position, each line is a move.\n\n"
               "(Engines without the ShowTree option send no tree.)");
}

void SearchTreeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), theme::Background);
    p.setRenderHint(QPainter::Antialiasing);
    if (items_.empty()) {
        paintEmpty(p);
        return;
    }
    const int n = int(items_.size());
    std::vector<bool> onPath(n, false);  // the hovered line, root to node
    for (int i = hover_; i >= 0; i = tree_.nodes[i].parent)
        onPath[i] = true;
    auto viewOf = [&](int i) { return view_.value(items_[i].key); };
    auto visitsLog = [&](int i) { return std::log10(tree_.nodes[i].visits + 1.0); };

    // Lines: the rest dimmed, then the main line in yellow, then the hovered line in white.
    for (int pass = 0; pass < 3; ++pass)
        for (int i = 1; i < n; ++i) {
            const bool hot = pass == 0 ? !items_[i].pv && !onPath[i] : pass == 1 ? items_[i].pv && !onPath[i] : onPath[i];
            if (!hot)
                continue;
            const View v = viewOf(i), pv = viewOf(tree_.nodes[i].parent);
            const QColor c = pass == 2 ? QColor(Qt::white) : pass == 1 ? theme::Yellow : QColor(0x9a, 0x9a, 0x9a);
            p.setOpacity(std::min(v.alpha, 1.0) * (pass == 0 ? 0.55 : 1.0));
            p.setPen(QPen(c, pass == 0 ? 0.8 + 0.45 * visitsLog(i) : 3 + 0.3 * visitsLog(i), Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(pv.x, pv.y), QPointF(v.x, v.y));
        }

    // Circles: filled = exact score, ring = cut off early.
    for (int i = 0; i < n; ++i) {
        const View v = viewOf(i);
        const double r = std::max(v.r, 0.1);
        p.setOpacity(std::min(v.alpha, 1.0));
        const QColor col = scoreColor(items_[i].score);
        if (i == 0) {
            p.setPen(QPen(theme::Yellow, 3));
            p.setBrush(theme::Panel);
        } else if (tree_.nodes[i].bound == 0) {
            p.setPen(Qt::NoPen);
            p.setBrush(col);
        } else {
            p.setPen(QPen(col, 2));
            p.setBrush(theme::Panel);
        }
        p.drawEllipse(QPointF(v.x, v.y), r, r);
        p.setBrush(Qt::NoBrush);
        if (items_[i].pv && i != 0) {
            p.setPen(QPen(theme::Yellow, 2.5));
            p.drawEllipse(QPointF(v.x, v.y), r + 2.5, r + 2.5);
        }
        if (i == hover_) {
            p.setPen(QPen(Qt::white, 3));
            p.drawEllipse(QPointF(v.x, v.y), r + 3, r + 3);
        }
    }
    p.setOpacity(1);

    // Root label: the engine, short.
    QFont bold = font();
    bold.setBold(true);
    p.setFont(bold);
    const QString shortName = engine_.startsWith("VerX") ? QStringLiteral("Vx") : engine_.left(2);
    const View root = viewOf(0);
    p.setPen(Qt::white);
    p.drawText(QRectF(root.x - 20, root.y - 20, 40, 40), Qt::AlignCenter, shortName);

    // Move labels, most important first: the hovered move, the main line, the three
    // best first moves, then first moves that got at least 10% of the search. A label
    // that would overlap one already drawn is left out (hover shows it anyway).
    std::vector<int> order;
    if (hover_ > 0)
        order.push_back(hover_);
    for (int i = 1; i < n; ++i)
        if (items_[i].pv)
            order.push_back(i);
    const auto &first = items_[0].kids;
    for (size_t k = 0; k < first.size() && k < 3; ++k)
        order.push_back(first[k]);
    for (int k : first)
        if (tree_.nodes[k].visits * 10 >= tree_.nodes[0].visits)
            order.push_back(k);
    std::vector<QRectF> taken;
    std::vector<bool> done(n, false);
    for (int i : order) {
        if (done[i])
            continue;
        done[i] = true;
        const Item &it = items_[i];
        const View v = viewOf(i);
        const QPointF at(v.x + std::cos(it.angle) * (v.r + 14), v.y + std::sin(it.angle) * (v.r + 14));
        const QRectF r = labelRect(p.font(), at, it.san).adjusted(-2, -1, 2, 1);
        if (i != hover_ && std::any_of(taken.begin(), taken.end(), [&](const QRectF &o) { return o.intersects(r); }))
            continue;
        taken.push_back(r);
        p.setOpacity(std::min(v.alpha, 1.0));
        outlinedText(p, at, it.san, it.pv ? theme::Yellow : theme::Text);
    }
    p.setOpacity(1);

    // Heading, top left.
    p.setFont(bold);
    p.setPen(theme::Text);
    const QString score = std::abs(tree_.score) > SearchTree::MateLimit
                              ? (tree_.score > 0 ? "sees a forced mate" : "sees it is getting mated")
                              : QString::asprintf("%+.2f", tree_.score / 100.0);
    p.drawText(QPointF(10, 20), QStringLiteral("%1  ·  depth %2  ·  %3").arg(engine_).arg(tree_.depth).arg(score));
    p.setFont(font());
    p.setPen(theme::TextDim);
    p.drawText(QPointF(10, 38), QStringLiteral("%1 positions drawn").arg(n));

    // Legend, bottom left.
    const QFontMetrics fm(font());
    const int lh = fm.height() + 2;
    int y = height() - 10 - 3 * lh;
    QLinearGradient g(10, 0, 50, 0);
    g.setColorAt(0, scoreColor(-150));
    g.setColorAt(0.5, scoreColor(0));
    g.setColorAt(1, scoreColor(150));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(QRectF(10, y - 5, 40, 10), 5, 5);
    p.setPen(theme::TextDim);
    p.drawText(QPointF(58, y + fm.ascent() / 2 - 1), "worse … better for " + engine_);
    y += lh;
    p.setBrush(scoreColor(0));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(24, y), 6, 6);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(scoreColor(0), 2));
    p.drawEllipse(QPointF(40, y), 5, 5);
    p.setPen(theme::TextDim);
    p.drawText(QPointF(58, y + fm.ascent() / 2 - 1), "exact score  /  cut off early");
    y += lh;
    p.setPen(QPen(theme::Yellow, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(12, y), QPointF(48, y));
    p.setPen(theme::TextDim);
    p.drawText(QPointF(58, y + fm.ascent() / 2 - 1), "main line  ·  size = positions searched");

    if (hover_ > 0)
        paintTooltip(p);
}

void SearchTreeWidget::paintTooltip(QPainter &p)
{
    const SearchTree::Node &node = tree_.nodes[hover_];
    const Item &it = items_[hover_];
    const QString text = QStringLiteral("%1\nscore: %2\n%3\npositions searched below: %4")
                             .arg(it.line, scoreText(it.score, engine_),
                                  node.bound == 0 ? "searched fully: exact score"
                                                  : "cut off early: enough to show it is not the best",
                                  QLocale().toString(node.visits));
    const QFontMetrics fm(font());
    QRect box = fm.boundingRect(QRect(0, 0, 340, 1000), Qt::TextWordWrap, text).adjusted(-10, -8, 10, 8);
    QPoint at = mouse_.toPoint() + QPoint(16, 16);
    if (at.x() + box.width() > width())
        at.rx() = int(mouse_.x()) - 16 - box.width();
    if (at.y() + box.height() > height())
        at.ry() = int(mouse_.y()) - 16 - box.height();
    box.moveTopLeft(QPoint(std::max(0, at.x()), std::max(0, at.y())));
    p.setPen(QPen(theme::Yellow, 1));
    p.setBrush(QColor(0x10, 0x10, 0x10));
    p.drawRoundedRect(box, 6, 6);
    p.setPen(theme::Text);
    p.drawText(box.adjusted(10, 8, -10, -8), Qt::TextWordWrap, text);
}

int SearchTreeWidget::nodeAt(const QPointF &pos) const
{
    int best = -1;
    double bestDist = 1e9;
    for (int i = 0; i < int(items_.size()); ++i) {
        const View v = view_.value(items_[i].key);
        const double d = std::hypot(v.x - pos.x(), v.y - pos.y());
        if (d < std::max(v.r + 5, 9.0) && d < bestDist) {
            best = i;
            bestDist = d;
        }
    }
    return best;
}

void SearchTreeWidget::mouseMoveEvent(QMouseEvent *e)
{
    mouse_ = e->position();
    const int h = nodeAt(mouse_);
    hover_ = h == 0 ? -1 : h;
    update();
}

void SearchTreeWidget::leaveEvent(QEvent *)
{
    hover_ = -1;
    update();
}
