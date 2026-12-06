#include "ui/mainwindow.h"
#include "game/gamecontroller.h"
#include "ui/boardwidget.h"
#include "ui/enginedebugwidget.h"
#include "ui/enginemanagerdialog.h"
#include "ui/engineoutputwidget.h"
#include "ui/evalbar.h"
#include "ui/movelistwidget.h"
#include "ui/newgamedialog.h"
#include "ui/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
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
#include <QStatusBar>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

using namespace chess;

namespace {

QLabel *sectionTitle(const QString &text)
{
    auto *l = new QLabel(text.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}

QLabel *makeClock()
{
    auto *l = new QLabel;
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPointSize(22);
    f.setBold(true);
    l->setFont(f);
    l->setTextFormat(Qt::RichText);
    return l;
}

// Side to move: bright cyan border. Running low (< 10 s): red time.
void setClock(QLabel *clock, const QString &name, const QString &time, bool active, bool low)
{
    clock->setStyleSheet(QStringLiteral("QLabel { background: #1c1c1c; border: 2px solid %1;"
                                        " border-radius: 4px; padding: 6px 12px; }")
                             .arg(active ? theme::Cyan.name() : QStringLiteral("#333")));
    QString timeColor = low ? theme::Red.name() : active ? theme::Text.name() : theme::TextDim.name();
    clock->setText(QStringLiteral("<table width='100%' cellpadding='0'><tr>"
                                  "<td valign='middle' style='color:%1; font-size:13pt'>%2</td>"
                                  "<td valign='middle' align='right' style='color:%3'>%4</td></tr></table>")
                       .arg(active ? theme::Text.name() : theme::TextDim.name(), name.toHtmlEscaped(),
                            timeColor, time));
}

// Holds the eval bar and the board side by side, both exactly as tall as the
// board's squares, centered in whatever space the window gives them.
class BoardArea : public QWidget {
public:
    BoardArea(EvalBar *bar, BoardWidget *board) : bar_(bar), board_(board)
    {
        bar->setParent(this);
        board->setParent(this);
        setMinimumSize(300, 260);
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        const int margin = 16, gap = 10, barWidth = bar_->width();
        int side = qMin(height() - 2 * margin, width() - 2 * margin - gap - barWidth);
        side = qMax(8, side / 8 * 8);  // whole squares only, like the board itself
        const int total = barWidth + gap + side;
        const int x = (width() - total) / 2, y = (height() - side) / 2;
        bar_->setGeometry(x, y, barWidth, side);
        board_->setGeometry(x + barWidth + gap, y, side, side);
    }

private:
    EvalBar *bar_;
    BoardWidget *board_;
};

} // namespace

MainWindow::MainWindow(const QString &engineStorePath, QWidget *parent)
    : QMainWindow(parent), engineStore_(engineStorePath)
{
    setWindowTitle("VerXgine");
    resize(1280, 860);

    controller_ = new GameController(this);
    board_ = new BoardWidget;
    evalBar_ = new EvalBar;
    sidePanel_ = createSidePanel();

    auto *boardHolder = new BoardArea(evalBar_, board_);

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(boardHolder);
    splitter->addWidget(sidePanel_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes({800, 460});
    splitter->setChildrenCollapsible(false);
    setCentralWidget(splitter);

    debug_ = new EngineDebugWidget;
    debugDock_ = new QDockWidget("Engine debug", this);
    debugDock_->setObjectName("engineDebug");
    debugDock_->setWidget(debug_);
    addDockWidget(Qt::BottomDockWidgetArea, debugDock_);
    resizeDocks({debugDock_}, {170}, Qt::Vertical);

    createMenus();

    connect(board_, &BoardWidget::moveChosen, controller_, &GameController::playHumanMove);
    connect(moveList_, &MoveListWidget::plyClicked, controller_, &GameController::setViewPly);
    connect(controller_, &GameController::movesChanged, this, &MainWindow::onMovesChanged);
    connect(controller_, &GameController::viewChanged, this, &MainWindow::refreshView);
    connect(controller_, &GameController::engineInfo, this,
            [this](Color side, const SearchInfo &i) { onEngineInfo(side, i); });
    connect(controller_, &GameController::engineLine, debug_, &EngineDebugWidget::addLine);
    connect(controller_, &GameController::message, this, &MainWindow::showMessage);
    connect(controller_, &GameController::gameOver, this, &MainWindow::updateClocks);

    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(100);
    connect(clockTimer_, &QTimer::timeout, this, &MainWindow::updateClocks);
    clockTimer_->start();

    statusBar()->setSizeGripEnabled(false);
    QString storeError;
    if (!engineStore_.load(&storeError))
        showMessage("Could not read the engine list: " + storeError);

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

    startGame(GameSetup(), White);
}

QWidget *MainWindow::createSidePanel()
{
    auto *panel = new QWidget;
    panel->setMinimumWidth(400);
    auto *v = new QVBoxLayout(panel);
    v->setContentsMargins(8, 16, 16, 16);
    v->setSpacing(8);

    // The top clock belongs to the player at the top of the board; flipping swaps them.
    blackClock_ = makeClock();
    whiteClock_ = makeClock();
    clockLayout_ = new QVBoxLayout;
    clockLayout_->setSpacing(8);
    clockLayout_->addWidget(blackClock_);
    clockLayout_->addWidget(whiteClock_);
    v->addLayout(clockLayout_);

    statusLabel_ = new QLabel;
    QFont sf = statusLabel_->font();
    sf.setPointSize(13);
    sf.setBold(true);
    statusLabel_->setFont(sf);
    statusLabel_->setWordWrap(true);
    v->addWidget(statusLabel_);

    // Moves above, engine output below, with a draggable divider between them.
    auto *movesPart = new QWidget;
    auto *mv = new QVBoxLayout(movesPart);
    mv->setContentsMargins(0, 4, 0, 4);
    mv->addWidget(sectionTitle("Moves"));
    moveList_ = new MoveListWidget;
    mv->addWidget(moveList_, 1);
    mv->addWidget(createNavigationBar());

    auto *enginePart = new QWidget;
    auto *ev = new QVBoxLayout(enginePart);
    ev->setContentsMargins(0, 4, 0, 0);
    ev->addWidget(sectionTitle("Engine output"));
    noEngineLabel_ = new QLabel("No engine in this game.");
    noEngineLabel_->setStyleSheet("color: #a8a8a8;");
    ev->addWidget(noEngineLabel_);
    for (Color c : {White, Black}) {
        engineOutput_[c] = new EngineOutputWidget;
        ev->addWidget(engineOutput_[c], 1);
    }

    auto *split = new QSplitter(Qt::Vertical);
    split->addWidget(movesPart);
    split->addWidget(enginePart);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    split->setSizes({300, 400});  // engine lines need the room more than the move list
    split->setChildrenCollapsible(false);
    v->addWidget(split, 1);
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
    button("⇅", "Flip board (Ctrl+F)", [this] { setFlipped(!board_->isFlipped()); });
    return bar;
}

void MainWindow::createMenus()
{
    // Entries for later milestones exist now but stay disabled, so the menu layout is final.
    QMenu *game = menuBar()->addMenu("&Game");
    game->addAction("&New game...", QKeySequence::New, this, &MainWindow::showNewGameDialog);
    game->addAction("S&top game", QKeySequence(Qt::CTRL | Qt::Key_Period), controller_,
                    &GameController::stopGame);
    game->addSeparator();
    game->addAction("&Save PGN...", QKeySequence::Save, this, &MainWindow::savePgn);
    game->addAction("Cop&y PGN", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), this, [this] {
        QApplication::clipboard()->setText(controller_->pgnText());
        statusBar()->showMessage("PGN copied to the clipboard.", 5000);
    });
    game->addAction("&Load PGN...", QKeySequence::Open)->setEnabled(false);
    game->addSeparator();
    game->addAction("&Copy FEN")->setEnabled(false);
    game->addAction("&Paste FEN")->setEnabled(false);
    game->addSeparator();
    game->addAction("&Quit", QKeySequence::Quit, qApp, &QApplication::quit);

    QMenu *engines = menuBar()->addMenu("&Engines");
    engines->addAction("&Manage engines...", QKeySequence(Qt::CTRL | Qt::Key_E), this,
                       &MainWindow::showEngineManager);

    QMenu *view = menuBar()->addMenu("&View");
    view->addAction("&Flip board", QKeySequence(Qt::CTRL | Qt::Key_F), this,
                    [this] { setFlipped(!board_->isFlipped()); });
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
    const Game &game = controller_->game();
    std::vector<bool> referee(game.plyCount());
    for (int ply = 1; ply <= game.plyCount(); ++ply)
        referee[ply - 1] = controller_->isRefereeMove(ply);
    moveList_->setGame(game, referee);
    // Illegal and referee moves blink red on the board.
    const int n = game.plyCount();
    if (n > 0 && (!game.moves()[n - 1].legal || controller_->isRefereeMove(n)))
        board_->flashMove(game.moves()[n - 1].move);
}

void MainWindow::refreshView()
{
    const Game &game = controller_->game();
    const int ply = controller_->viewPly();
    const Position &pos = game.positionAt(ply);

    board_->setPosition(pos);
    board_->setLastMove(ply > 0 ? game.moves()[ply - 1].move : Move());
    board_->setAllowedMoves(controller_->humanMoves());
    board_->setFreeMoves(controller_->humanCanMoveFreely());
    moveList_->setCurrentPly(ply);
    evalBar_->setEvaluation(evaluationAt(ply));

    updateClocks();

    QString status = controller_->statusText();
    if (!controller_->isAtLatestPly())
        status += QStringLiteral("   (viewing move %1 of %2)").arg(ply).arg(game.plyCount());
    statusLabel_->setText(status);
    statusLabel_->setStyleSheet(game.isOver() ? QStringLiteral("color: %1;").arg(theme::Yellow.name())
                                              : QString());
}

void MainWindow::updateClocks()
{
    // The border follows the real game, not the browsed position.
    const Game &game = controller_->game();
    const bool live = controller_->isRunning() && !controller_->isStartingEngines();
    const bool hasClock = controller_->setup().timeControl.hasClock();
    for (Color c : {White, Black}) {
        qint64 ms = controller_->remainingMs(c);
        bool active = live && game.position().sideToMove() == c;
        setClock(c == White ? whiteClock_ : blackClock_, controller_->playerName(c),
                 hasClock ? formatClock(ms) : QStringLiteral("–"), active, hasClock && ms < 10000);
    }
}

void MainWindow::showNewGameDialog()
{
    NewGameDialog dlg(engineStore_.engines(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    startGame(dlg.setup(), dlg.viewerColor());
}

void MainWindow::startGame(const GameSetup &setup, Color viewer)
{
    debug_->clear();
    setFlipped(viewer == Black);
    controller_->newGame(setup);
    // One output panel per engine; none for human players.
    bool any = false;
    for (Color c : {White, Black}) {
        const bool engine = !setup.isHuman(c);
        engineOutput_[c]->setVisible(engine);
        if (engine)
            engineOutput_[c]->setEngine(setup.engines[c]->name, c);
        any |= engine;
    }
    noEngineLabel_->setVisible(!any);
}

void MainWindow::setFlipped(bool flipped)
{
    board_->setFlipped(flipped);
    evalBar_->setFlipped(flipped);
    clockLayout_->removeWidget(whiteClock_);
    clockLayout_->removeWidget(blackClock_);
    clockLayout_->addWidget(flipped ? whiteClock_ : blackClock_);
    clockLayout_->addWidget(flipped ? blackClock_ : whiteClock_);
}

std::optional<Evaluation> MainWindow::evaluationAt(int ply) const
{
    // Live position: the running search. Otherwise the search behind the last engine
    // move up to this ply (a human reply does not erase the engine's verdict).
    if (controller_->isAtLatestPly())
        if (auto info = controller_->currentInfo())
            return Evaluation::fromInfo(*info, controller_->game().position().sideToMove());
    for (int p = ply; p >= 1 && p >= ply - 1; --p)
        if (auto info = controller_->moveInfo(p))
            return Evaluation::fromInfo(*info, controller_->game().positionAt(p - 1).sideToMove());
    return std::nullopt;
}

void MainWindow::onEngineInfo(int side, const SearchInfo &info)
{
    const Game &game = controller_->game();
    engineOutput_[side]->addInfo(info, game.position(), game.plyCount());
    if (controller_->isAtLatestPly() && info.hasScore && !info.pv.isEmpty())
        evalBar_->setEvaluation(Evaluation::fromInfo(info, Color(side)));
}

void MainWindow::showEngineManager()
{
    EngineManagerDialog dlg(engineStore_.engines(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    engineStore_.engines() = dlg.engines();
    QString error;
    if (!engineStore_.save(&error))
        showMessage("Could not save the engine list: " + error);
    else
        statusBar()->showMessage("Engines saved. Changes apply from the next game.", 6000);
}

void MainWindow::savePgn()
{
    // Start in the folder used last time; the first time, in Documents.
    QSettings st;
    QString dir = st.value("pgn/lastDir", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
    if (!QDir(dir).exists())
        dir = QDir::homePath();
    QString path = QFileDialog::getSaveFileName(this, "Save PGN", dir + "/" + controller_->suggestedFileName(),
                                                "PGN files (*.pgn);;All files (*)");
    if (path.isEmpty())
        return;
    if (!path.endsWith(".pgn", Qt::CaseInsensitive) && !QFileInfo(path).fileName().contains('.'))
        path += ".pgn";
    QString error;
    if (!saveGameTo(path, &error)) {
        showMessage("Could not save the PGN: " + error);
        return;
    }
    st.setValue("pgn/lastDir", QFileInfo(path).absolutePath());
    statusBar()->showMessage("Saved " + path, 8000);
}

bool MainWindow::saveGameTo(const QString &path, QString *error) const
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        *error = f.errorString();
        return false;
    }
    f.write(controller_->pgnText().toUtf8());
    if (!f.commit()) {
        *error = f.errorString();
        return false;
    }
    return true;
}

void MainWindow::showMessage(const QString &text)
{
    statusBar()->showMessage(text, 10000);
    debug_->addMessage(text);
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
