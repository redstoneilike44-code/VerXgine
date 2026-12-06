#include "ui/mainwindow.h"
#include "game/gamecontroller.h"
#include "ui/boardwidget.h"
#include "ui/movelistwidget.h"
#include "ui/theme.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QVBoxLayout>

using namespace chess;

namespace {

QLabel *sectionTitle(const QString &text)
{
    auto *l = new QLabel(text.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}

QLabel *makeClock(const QString &side)
{
    auto *l = new QLabel(QStringLiteral("%1   --:--").arg(side));
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPointSize(22);
    f.setBold(true);
    l->setFont(f);
    return l;
}

// The side to move gets a bright border; the other clock stays quiet.
void styleClock(QLabel *clock, bool active)
{
    clock->setStyleSheet(QStringLiteral("QLabel { background: #1c1c1c; border: 2px solid %1;"
                                        " border-radius: 4px; padding: 6px 12px; color: #ececec; }")
                             .arg(active ? theme::Cyan.name() : QStringLiteral("#333")));
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("VerXgine");
    resize(1280, 860);

    controller_ = new GameController(this);
    board_ = new BoardWidget;
    sidePanel_ = createSidePanel();

    auto *boardHolder = new QWidget;
    auto *boardLayout = new QHBoxLayout(boardHolder);
    boardLayout->setContentsMargins(16, 16, 8, 16);
    boardLayout->addWidget(board_);

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(boardHolder);
    splitter->addWidget(sidePanel_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    setCentralWidget(splitter);

    debugLog_ = new QPlainTextEdit;
    debugLog_->setReadOnly(true);
    debugLog_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    debugLog_->setPlaceholderText("Raw UCI traffic will appear here.");
    debugDock_ = new QDockWidget("Engine debug", this);
    debugDock_->setObjectName("engineDebug");
    debugDock_->setWidget(debugLog_);
    addDockWidget(Qt::BottomDockWidgetArea, debugDock_);
    resizeDocks({debugDock_}, {160}, Qt::Vertical);

    createMenus();

    connect(board_, &BoardWidget::moveChosen, controller_, &GameController::playHumanMove);
    connect(moveList_, &MoveListWidget::plyClicked, controller_, &GameController::setViewPly);
    connect(controller_, &GameController::movesChanged, this, &MainWindow::onMovesChanged);
    connect(controller_, &GameController::viewChanged, this, &MainWindow::refreshView);

    // Browsing keys work wherever the focus is, as in most chess GUIs.
    auto nav = [this](QKeySequence key, auto fn) {
        auto *sc = new QShortcut(key, this);
        sc->setContext(Qt::WindowShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    nav(Qt::Key_Left, [this] { controller_->setViewPly(controller_->viewPly() - 1); });
    nav(Qt::Key_Right, [this] { controller_->setViewPly(controller_->viewPly() + 1); });
    nav(Qt::Key_Home, [this] { controller_->setViewPly(0); });
    nav(Qt::Key_End, [this] { controller_->setViewPly(controller_->game().plyCount()); });

    controller_->newGame();
}

QWidget *MainWindow::createSidePanel()
{
    auto *panel = new QWidget;
    panel->setMinimumWidth(300);
    auto *v = new QVBoxLayout(panel);
    v->setContentsMargins(8, 16, 16, 16);
    v->setSpacing(8);

    // Black's clock on top, White's below: matches the default board orientation.
    blackClock_ = makeClock("Black");
    whiteClock_ = makeClock("White");
    v->addWidget(blackClock_);
    v->addWidget(whiteClock_);

    statusLabel_ = new QLabel;
    QFont sf = statusLabel_->font();
    sf.setPointSize(13);
    sf.setBold(true);
    statusLabel_->setFont(sf);
    statusLabel_->setWordWrap(true);
    v->addWidget(statusLabel_);

    v->addSpacing(4);
    v->addWidget(sectionTitle("Moves"));
    moveList_ = new MoveListWidget;
    v->addWidget(moveList_, 3);
    v->addWidget(createNavigationBar());

    v->addSpacing(8);
    v->addWidget(sectionTitle("Engine output"));
    engineOutput_ = new QPlainTextEdit;
    engineOutput_->setReadOnly(true);
    engineOutput_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    engineOutput_->setPlaceholderText("No engine running.");
    v->addWidget(engineOutput_, 2);
    return panel;
}

QWidget *MainWindow::createNavigationBar()
{
    auto *bar = new QWidget;
    auto *h = new QHBoxLayout(bar);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(4);
    auto button = [&](const QString &text, const QString &tip, auto fn) {
        auto *b = new QPushButton(text);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, fn);
        h->addWidget(b);
    };
    button("⏮", "First position (Home)", [this] { controller_->setViewPly(0); });
    button("◀", "Previous move (Left)", [this] { controller_->setViewPly(controller_->viewPly() - 1); });
    button("▶", "Next move (Right)", [this] { controller_->setViewPly(controller_->viewPly() + 1); });
    button("⏭", "Last position (End)", [this] { controller_->setViewPly(controller_->game().plyCount()); });
    button("⇅", "Flip board (Ctrl+F)", [this] { board_->flip(); });
    return bar;
}

void MainWindow::createMenus()
{
    // Entries for later milestones exist now but stay disabled, so the menu layout is final.
    QMenu *game = menuBar()->addMenu("&Game");
    game->addAction("&New game", QKeySequence::New, this, [this] { controller_->newGame(); });
    game->addSeparator();
    game->addAction("&Save PGN...", QKeySequence::Save)->setEnabled(false);
    game->addAction("&Load PGN...", QKeySequence::Open)->setEnabled(false);
    game->addSeparator();
    game->addAction("&Copy FEN")->setEnabled(false);
    game->addAction("&Paste FEN")->setEnabled(false);
    game->addSeparator();
    game->addAction("&Quit", QKeySequence::Quit, qApp, &QApplication::quit);

    QMenu *engines = menuBar()->addMenu("&Engines");
    engines->addAction("&Manage engines...")->setEnabled(false);

    QMenu *view = menuBar()->addMenu("&View");
    view->addAction("&Flip board", QKeySequence(Qt::CTRL | Qt::Key_F), board_, &BoardWidget::flip);
    view->addSeparator();
    QAction *side = view->addAction("&Side panel");
    side->setCheckable(true);
    side->setChecked(true);
    connect(side, &QAction::toggled, sidePanel_, &QWidget::setVisible);
    QAction *debug = debugDock_->toggleViewAction();
    debug->setText("Engine &debug");
    debug->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    view->addAction(debug);

    QMenu *help = menuBar()->addMenu("&Help");
    help->addAction("&About VerXgine", this, &MainWindow::showAbout);
}

void MainWindow::onMovesChanged()
{
    moveList_->setGame(controller_->game());
}

void MainWindow::refreshView()
{
    const Game &game = controller_->game();
    const int ply = controller_->viewPly();
    const Position &pos = game.positionAt(ply);

    board_->setPosition(pos);
    board_->setLastMove(ply > 0 ? game.moves()[ply - 1].move : Move());
    board_->setAllowedMoves(controller_->humanMoves());
    moveList_->setCurrentPly(ply);

    // The clock border follows the real game, not the browsed position.
    const bool whiteToMove = game.position().sideToMove() == White;
    styleClock(whiteClock_, !game.isOver() && whiteToMove);
    styleClock(blackClock_, !game.isOver() && !whiteToMove);

    QString status = controller_->statusText();
    if (!controller_->isAtLatestPly())
        status += QStringLiteral("   (viewing move %1 of %2)").arg(ply).arg(game.plyCount());
    statusLabel_->setText(status);
    statusLabel_->setStyleSheet(game.isOver() ? QStringLiteral("color: %1;").arg(theme::Yellow.name())
                                              : QString());
}

void MainWindow::showAbout()
{
    QDialog dlg(this);
    dlg.setWindowTitle("About VerXgine");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(24, 24, 24, 16);

    auto *logo = new QLabel;
    logo->setPixmap(QPixmap(":/verxgine_logo.png")
                        .scaled(200, 200, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    logo->setAlignment(Qt::AlignCenter);
    v->addWidget(logo);

    auto *text = new QLabel(QStringLiteral(
        "<h2>VerXgine %1</h2>"
        "<p>A desktop chess GUI for UCI engines.</p>"
        "<p>Copyright &copy; 2026 redstoneilike44-code<br>"
        "License: GPL-3.0-or-later</p>"
        "<p style='color:#a8a8a8'>Pieces: Colin M.L. Burnett (GPL-2.0-or-later)</p>")
                                .arg(QApplication::applicationVersion()));
    text->setAlignment(Qt::AlignCenter);
    v->addWidget(text);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    v->addWidget(buttons);
    dlg.exec();
}
