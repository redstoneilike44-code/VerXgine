#include "ui/movelistwidget.h"
#include "ui/theme.h"

#include <QHeaderView>

using namespace chess;

namespace {
constexpr int PlyRole = Qt::UserRole;
}

MoveListWidget::MoveListWidget(QWidget *parent) : QTableWidget(0, 2, parent)
{
    setHorizontalHeaderLabels({"White", "Black"});
    horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    horizontalHeader()->setHighlightSections(false);
    verticalHeader()->setDefaultSectionSize(26);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    setEditTriggers(NoEditTriggers);
    setSelectionMode(SingleSelection);
    setSelectionBehavior(SelectItems);
    setShowGrid(false);
    setFocusPolicy(Qt::NoFocus);  // arrow keys belong to the main window's navigation
    QFont f = font();
    f.setPointSize(11);
    setFont(f);

    connect(this, &QTableWidget::currentCellChanged, this, [this](int row, int col) {
        if (updating_ || row < 0)
            return;
        if (QTableWidgetItem *it = item(row, col)) {
            bool ok = false;
            int ply = it->data(PlyRole).toInt(&ok);
            if (ok)
                emit plyClicked(ply);
        }
    });
}

void MoveListWidget::setGame(const Game &game, const std::vector<bool> &refereeMoves)
{
    updating_ = true;
    const Position &start = game.startPosition();
    plyOffset_ = start.sideToMove() == Black ? 1 : 0;
    const int plies = game.plyCount();
    const int rows = (plies + plyOffset_ + 1) / 2;
    setRowCount(rows);

    QStringList numbers;
    for (int r = 0; r < rows; ++r)
        numbers << QString::number(start.fullmoveNumber() + r);
    setVerticalHeaderLabels(numbers);

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < 2; ++c) {
            int index = r * 2 + c - plyOffset_;  // index into game.moves()
            auto *it = new QTableWidgetItem;
            if (index >= 0 && index < plies) {
                const PlayedMove &pm = game.moves()[index];
                it->setText(QString::fromStdString(pm.san));
                it->setData(PlyRole, index + 1);
                const bool referee = index < int(refereeMoves.size()) && refereeMoves[index];
                if (!pm.legal || referee) {
                    // Anarchy moves: bright red (referee captures: orange), bold, impossible to miss.
                    it->setForeground(referee ? theme::Orange : theme::Red);
                    QFont f = font();
                    f.setBold(true);
                    it->setFont(f);
                    it->setToolTip(referee ? "Referee: the hanging king is captured" : "Illegal move");
                    if (referee)
                        it->setText(it->text() + "  (K)");
                }
            } else {
                it->setText(index < 0 ? "…" : "");
                it->setFlags(Qt::NoItemFlags);
            }
            setItem(r, c, it);
        }
    updating_ = false;
}

void MoveListWidget::setCurrentPly(int ply)
{
    updating_ = true;
    if (ply <= 0) {
        setCurrentCell(-1, -1);
        clearSelection();
        scrollToTop();
    } else {
        int cell = ply - 1 + plyOffset_;
        setCurrentCell(cell / 2, cell % 2);
        scrollToItem(item(cell / 2, cell % 2));
    }
    updating_ = false;
}
