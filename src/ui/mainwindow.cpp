#include "ui/mainwindow.h"
#include "game/gamecontroller.h"
#include "audio/soundplayer.h"
#include "ui/boardwidget.h"
#include "ui/enginedebugwidget.h"
#include "ui/enginemanagerdialog.h"
#include "ui/engineoutputwidget.h"
#include "ui/evalbar.h"
#include "ui/movelistwidget.h"
#include "ui/newgamedialog.h"
#include "ui/matchdialog.h"
#include "ui/matchwidget.h"
#include "ui/searchtreewidget.h"
#include "ui/theme.h"

#include "chess/pgn.h"

#include <QApplication>
#include <QActionGroup>
#include <QCloseEvent>
#include <QSvgRenderer>
#include <QDesktopServices>
#include <QSlider>
#include <QWidgetAction>
#include <QFile>
#include <QInputDialog>
#include <QMessageBox>
#include <QMimeData>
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
#include <QPainter>
#include <QPainterPath>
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

// Navigation symbols, painted from simple shapes. Font glyphs like ⏭ come from
// whichever fallback font has them (often a taller emoji font), which made one
// button bigger than the rest.
enum class NavIcon { First, Previous, Next, Last, Flip };

QIcon navIcon(NavIcon kind)
{
    constexpr int S = 18;  // logical size; drawn at 3x for sharp edges on HiDPI
    QPixmap pm(S * 3, S * 3);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(3);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(theme::Text);
    auto triangle = [&](double x, bool right) {  // 8 wide, 12 high, centered vertically
        QPainterPath path;
        path.moveTo(right ? x : x + 8, 3);
        path.lineTo(right ? x + 8 : x, 9);
        path.lineTo(right ? x : x + 8, 15);
        path.closeSubpath();
        p.drawPath(path);
    };
    auto bar = [&](double x) { p.drawRect(QRectF(x, 3, 2.5, 12)); };
    switch (kind) {
    case NavIcon::First:    bar(3);  triangle(6.5, false); break;
    case NavIcon::Previous: triangle(5, false); break;
    case NavIcon::Next:     triangle(5, true); break;
    case NavIcon::Last:     triangle(3.5, true); bar(12.5); break;
    case NavIcon::Flip: {
        // Up arrow on the left, down arrow on the right.
        QPen pen(theme::Text, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(6, 4), QPointF(6, 14));
        p.drawPolyline(QPolygonF({{3, 7}, {6, 4}, {9, 7}}));
        p.drawLine(QPointF(12, 4), QPointF(12, 14));
        p.drawPolyline(QPolygonF({{9, 11}, {12, 14}, {15, 11}}));
        break;
    }
    }
    p.end();
    return QIcon(pm);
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
    setAcceptDrops(true);  // drop a .pgn file to load it
    // Tests pass their own engine list: keep their auto-saved games next to it,
    // out of the user's real collection.
    autoSavePath_ = engineStorePath == EngineStore::defaultPath()
                        ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/verxgine/games.pgn"
                        : QFileInfo(engineStorePath).absolutePath() + "/games.pgn";

    controller_ = new GameController(this);
    // Tests run offscreen: they must never make noise, so the player only takes notes there.
    sound_ = new SoundPlayer(QGuiApplication::platformName() == "offscreen", this);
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

    // Search tree: hidden until asked for, since printing the tree costs the engine a little.
    tree_ = new SearchTreeWidget;
    treeDock_ = new QDockWidget("Search tree", this);
    treeDock_->setObjectName("searchTree");
    treeDock_->setWidget(tree_);
    addDockWidget(Qt::RightDockWidgetArea, treeDock_);
    treeDock_->hide();

    // Match: shown when a match starts, next to the engine debug panel.
    matchWidget_ = new MatchWidget;
    matchDock_ = new QDockWidget("Match", this);
    matchDock_->setObjectName("match");
    matchDock_->setWidget(matchWidget_);
    addDockWidget(Qt::BottomDockWidgetArea, matchDock_);
    tabifyDockWidget(debugDock_, matchDock_);
    matchDock_->hide();

    {
        QSettings look;
        board_->setPieceSet(PieceSet::byId(look.value("look/pieces", PieceSet::DefaultId).toString()));
        board_->setBoardTheme(BoardTheme::byId(look.value("look/board", BoardTheme::DefaultId).toString()));
        board_->setAnimationsEnabled(look.value("look/animate", true).toBool());
    }
    createMenus();
    // Window size, dock and panel layout as the user left them.
    QSettings st;
    restoreGeometry(st.value("window/geometry").toByteArray());
    restoreState(st.value("window/state").toByteArray());
    connect(controller_, &GameController::gameOver, this, &MainWindow::autoSave);
    connect(controller_, &GameController::gameOver, this, &MainWindow::onMatchGameOver);  // after saving
    connect(controller_, &GameController::gameOver, this, [this] {
        if (controller_->game().termination() == Termination::Adjourned)
            return;  // "Stop game" is not an ending
        // Won, lost or drawn from your side; only You vs Engine has a side to take.
        std::optional<Color> viewer;
        if (controller_->mode() == GameController::Mode::HumanVsEngine)
            viewer = controller_->setup().isHuman(White) ? White : Black;
        sound_->play(SoundPlayer::endSoundFor(controller_->game().result(), viewer));
    });
    // The panel being open is what turns ShowTree on (restoreState may have opened it).
    connect(treeDock_, &QDockWidget::visibilityChanged, this, [this] {
        controller_->setSearchTree(!treeDock_->isHidden());
    });
    controller_->setSearchTree(!treeDock_->isHidden());
    connect(controller_, &GameController::movesChanged, this, &MainWindow::updateTitle);

    connect(board_, &BoardWidget::moveChosen, controller_, &GameController::playHumanMove);
    connect(moveList_, &MoveListWidget::plyClicked, controller_, &GameController::setViewPly);
    connect(controller_, &GameController::movesChanged, this, &MainWindow::onMovesChanged);
    connect(controller_, &GameController::viewChanged, this, &MainWindow::refreshView);
    connect(controller_, &GameController::engineInfo, this,
            [this](Color side, const SearchInfo &i) { onEngineInfo(side, i); });
    connect(controller_, &GameController::engineLine, debug_, &EngineDebugWidget::addLine);
    connect(controller_, &GameController::message, this, &MainWindow::showMessage);
    connect(controller_, &GameController::gameOver, this, &MainWindow::updateClocks);

    analyzer_ = new Analyzer(this);
    connect(analyzer_, &Analyzer::info, this, &MainWindow::onAnalysisInfo);
    connect(analyzer_, &Analyzer::paused, this, [this](const QString &reason) {
        analysisOutput_->showNote(reason);
        board_->setHintMove(Move());
    });
    connect(analyzer_, &Analyzer::engineLine, this, [this](const QString &engine, bool sent, const QString &line) {
        debug_->addLine(analyzer_->position().sideToMove(), engine + " (analysis)", sent, line);
    });
    connect(analyzer_, &Analyzer::message, this, &MainWindow::showMessage);
    connect(analyzer_, &Analyzer::failed, this, [this](const QString &reason) {
        showMessage("Analysis stopped: " + reason);
        setAnalysis(false);
    });
    // The tree panel turns ShowTree on; for the analysis engine that takes a restart.
    connect(treeDock_, &QDockWidget::visibilityChanged, this, [this] {
        if (isAnalyzing() && treeDock_->isHidden() == analysisTreeOn_) {
            setAnalysis(false);
            setAnalysis(true);
        }
    });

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
    nav(Qt::Key_Right, [this] { stepForward(); });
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
    blackClock_->setObjectName("blackClock");
    whiteClock_->setObjectName("whiteClock");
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
    analysisOutput_ = new EngineOutputWidget;
    analysisOutput_->setObjectName("analysisOutput");
    analysisOutput_->hide();
    ev->addWidget(analysisOutput_, 1);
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
    // One fixed size for all five, centered: they never stretch apart.
    h->addStretch(1);
    auto button = [&](NavIcon icon, const QString &name, const QString &tip, auto fn) {
        auto *b = new QPushButton;
        b->setObjectName(name);
        b->setIcon(navIcon(icon));
        b->setIconSize(QSize(18, 18));
        b->setFixedSize(76, 32);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, fn);
        h->addWidget(b);
    };
    button(NavIcon::First, "navFirst", "First position (Home)", [this] { controller_->setViewPly(0); });
    button(NavIcon::Previous, "navPrevious", "Previous move (Left)",
           [this] { controller_->setViewPly(controller_->viewPly() - 1); });
    button(NavIcon::Next, "navNext", "Next move (Right)", [this] { stepForward(); });
    button(NavIcon::Last, "navLast", "Last position (End)",
           [this] { controller_->setViewPly(controller_->game().plyCount()); });
    button(NavIcon::Flip, "navFlip", "Flip board (Ctrl+F)", [this] { setFlipped(!board_->isFlipped()); });
    h->addStretch(1);
    return bar;
}

void MainWindow::createMenus()
{
    QMenu *game = menuBar()->addMenu("&Game");
    game->addAction("&New game...", QKeySequence::New, this, &MainWindow::showNewGameDialog);
    game->addAction("S&top game", QKeySequence(Qt::CTRL | Qt::Key_Period), controller_,
                    &GameController::stopGame);
    game->addAction("New &match...", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), this,
                    &MainWindow::showMatchDialog);
    stopMatchAction_ = game->addAction("Stop matc&h", this, [this] {
        stopMatch("Match stopped.");
        controller_->stopGame();
    });
    stopMatchAction_->setEnabled(false);
    game->addSeparator();
    game->addAction("&Save PGN...", QKeySequence::Save, this, &MainWindow::savePgn);
    game->addAction("Cop&y PGN", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), this, [this] {
        QApplication::clipboard()->setText(controller_->pgnText());
        statusBar()->showMessage("PGN copied to the clipboard.", 5000);
    });
    game->addAction("&Load PGN...", QKeySequence::Open, this, &MainWindow::loadPgn);
    autoSaveAction_ = game->addAction("Save games &automatically");
    autoSaveAction_->setCheckable(true);
    autoSaveAction_->setChecked(QSettings().value("autoSave", true).toBool());
    autoSaveAction_->setToolTip("Every finished or stopped game is added to " + autoSavePath_);
    connect(autoSaveAction_, &QAction::toggled, this, [](bool on) { QSettings().setValue("autoSave", on); });
    game->addAction("Open saved &games...", this, [this] {
        if (QFile::exists(autoSavePath_))
            loadPgnFile(autoSavePath_);
        else
            showMessage("No games saved yet. They go to " + autoSavePath_);
    });
    game->addSeparator();
    game->addAction("&Copy FEN", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C), this, [this] {
        // The position on the board, which may be an earlier one while browsing.
        const QString fen = QString::fromStdString(controller_->game().positionAt(controller_->viewPly()).fen());
        QApplication::clipboard()->setText(fen);
        statusBar()->showMessage("FEN copied: " + fen, 6000);
    });
    game->addAction("&Paste FEN", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_V), this,
                    [this] { pasteFen(QApplication::clipboard()->text()); });
    game->addSeparator();
    resignAction_ = game->addAction("&Resign", QKeySequence(Qt::CTRL | Qt::Key_R), this, [this] {
        if (QMessageBox::question(this, "Resign", "Resign this game?") == QMessageBox::Yes)
            controller_->resign();
    });
    resignAction_->setEnabled(false);
    game->addSeparator();
    // close(), not qApp->quit(): the running-game question and auto-save live in closeEvent.
    game->addAction("&Quit", QKeySequence::Quit, this, &QWidget::close);

    QMenu *engines = menuBar()->addMenu("&Engines");
    engines->addAction("&Manage engines...", QKeySequence(Qt::CTRL | Qt::Key_E), this,
                       &MainWindow::showEngineManager);

    QMenu *analysis = menuBar()->addMenu("&Analysis");
    analyzeAction_ = analysis->addAction("&Analyze", QKeySequence(Qt::CTRL | Qt::Key_L));
    analyzeAction_->setCheckable(true);
    analyzeAction_->setToolTip("The engine thinks about the shown position until you turn it off");
    connect(analyzeAction_, &QAction::toggled, this, [this](bool on) { setAnalysis(on); });
    QMenu *analysisEngineMenu = analysis->addMenu("&Engine");
    connect(analysisEngineMenu, &QMenu::aboutToShow, this,
            [this, analysisEngineMenu] { fillAnalysisEngineMenu(analysisEngineMenu); });
    hintAction_ = analysis->addAction("&Best move arrow");
    hintAction_->setCheckable(true);
    hintAction_->setChecked(QSettings().value("analysis/arrow", true).toBool());
    connect(hintAction_, &QAction::toggled, this, [this](bool on) {
        QSettings().setValue("analysis/arrow", on);
        if (!on)
            board_->setHintMove(Move());
    });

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
    // Pieces and board: rebuilt each time they open, so newly added own sets show up.
    QMenu *pieces = view->addMenu("&Pieces");
    connect(pieces, &QMenu::aboutToShow, this, [this, pieces] { fillPiecesMenu(pieces); });
    fillPiecesMenu(pieces);
    QMenu *boardMenu = view->addMenu("&Board");
    connect(boardMenu, &QMenu::aboutToShow, this, [this, boardMenu] { fillBoardMenu(boardMenu); });
    fillBoardMenu(boardMenu);

    QAction *animate = view->addAction("&Animate moves");
    animate->setCheckable(true);
    animate->setChecked(board_->animationsEnabled());
    connect(animate, &QAction::toggled, this, [this](bool on) {
        board_->setAnimationsEnabled(on);
        QSettings().setValue("look/animate", on);
    });

    QMenu *soundMenu = view->addMenu("S&ound");
    QAction *soundOn = soundMenu->addAction("&Sounds");
    soundOn->setCheckable(true);
    soundOn->setChecked(sound_->isEnabled());
    soundOn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    connect(soundOn, &QAction::toggled, sound_, &SoundPlayer::setEnabled);
    // Volume: a slider right in the menu; letting go plays a move sound as a sample.
    auto *volumeRow = new QWidget;
    auto *vh = new QHBoxLayout(volumeRow);
    vh->setContentsMargins(28, 4, 12, 4);
    vh->addWidget(new QLabel("Volume"));
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setObjectName("volume");
    slider->setRange(0, 100);
    slider->setValue(sound_->volume());
    slider->setMinimumWidth(140);
    auto *percent = new QLabel(QString::number(sound_->volume()) + " %");
    percent->setMinimumWidth(QFontMetrics(percent->font()).horizontalAdvance("100 %"));
    vh->addWidget(slider, 1);
    vh->addWidget(percent);
    connect(slider, &QSlider::valueChanged, this, [this, percent](int v) {
        sound_->setVolume(v);
        percent->setText(QString::number(v) + " %");
    });
    connect(slider, &QSlider::sliderReleased, this, [this] { sound_->play(sound::Sound::Move); });
    auto *volumeAction = new QWidgetAction(soundMenu);
    volumeAction->setDefaultWidget(volumeRow);
    soundMenu->addAction(volumeAction);
    soundMenu->addSeparator();
    soundMenu->addAction("&Own sounds...", this, &MainWindow::showSoundFolder);

    QAction *tree = treeDock_->toggleViewAction();
    tree->setText("Search &tree");
    tree->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    view->addAction(tree);

    QMenu *help = menuBar()->addMenu("&Help");
    help->addAction("&Keyboard shortcuts", QKeySequence(Qt::Key_F1), this, &MainWindow::showShortcuts);
    help->addAction("&About VerXgine", this, &MainWindow::showAbout);
}

void MainWindow::stepForward()
{
    const int ply = controller_->viewPly() + 1;
    if (ply > controller_->game().plyCount())
        return;
    controller_->setViewPly(ply);
    sound_->play(SoundPlayer::soundFor(controller_->game(), ply));
}

void MainWindow::playSoundsForNewMoves()
{
    const Game &game = controller_->game();
    const int n = game.plyCount();
    // A new game or a loaded one: nothing to play, just start counting from here.
    if (n <= soundedPlies_ || controller_->isLoadedGame() || n > soundedPlies_ + 1) {
        soundedPlies_ = n;
        if (n == 0)
            lowTimeWarned_ = {false, false};
        return;
    }
    soundedPlies_ = n;
    // A move that ends the game gets the game-end sound instead (from gameOver).
    if (!game.isOver())
        sound_->play(SoundPlayer::soundFor(game, n));
}

void MainWindow::onMovesChanged()
{
    playSoundsForNewMoves();
    const Game &game = controller_->game();
    std::vector<bool> referee(game.plyCount());
    for (int ply = 1; ply <= game.plyCount(); ++ply)
        referee[ply - 1] = controller_->isRefereeMove(ply);
    moveList_->setGame(game, referee);
    // Illegal and referee moves blink red on the board.
    const int n = game.plyCount();
    if (n > 0 && !controller_->isLoadedGame() && (!game.moves()[n - 1].legal || controller_->isRefereeMove(n)))
        board_->flashMove(game.moves()[n - 1].move);
}

void MainWindow::refreshView()
{
    const Game &game = controller_->game();
    const int ply = controller_->viewPly();
    const Position &pos = game.positionAt(ply);

    board_->setPosition(pos);
    board_->setLastMove(ply > 0 ? game.moves()[ply - 1].move : Move());
    // One step forward (a move played, or →) slides the move in; one step back slides it
    // back. Jumps, new games and loaded games just show the position.
    // Moves the rules forbid (anarchy) teleport instead.
    const int previous = shownPly_;
    shownPly_ = ply;
    if (previous >= 0 && ply == previous + 1) {
        const PlayedMove &pm = game.moves()[ply - 1];
        board_->animateMove(game.positionAt(ply - 1), pm.move, !pm.legal);
    } else if (previous >= 0 && ply == previous - 1 && ply < game.plyCount()) {
        const PlayedMove &pm = game.moves()[ply];
        board_->animateMove(game.positionAt(ply), pm.move, !pm.legal, true);
    }
    board_->setAllowedMoves(controller_->humanMoves());
    board_->setFreeMoves(controller_->humanCanMoveFreely());
    moveList_->setCurrentPly(ply);
    if (isAnalyzing())
        analyzer_->setPosition(pos);
    evalBar_->setEvaluation(isAnalyzing() && analysisEval_ && analysisEvalId_ == analyzer_->searchId()
                                ? analysisEval_
                                : evaluationAt(ply));

    updateClocks();

    QString status = controller_->statusText();
    if (isAnalyzing())
        status += "   · Analysis: " + analyzer_->engineName();
    if (matchRunning_ && match_)
        status += QStringLiteral("   · Match game %1 of %2").arg(match_->played() + 1).arg(match_->setup().games);
    if (!controller_->isAtLatestPly())
        status += QStringLiteral("   (viewing move %1 of %2)").arg(ply).arg(game.plyCount());
    statusLabel_->setText(status);
    resignAction_->setEnabled(controller_->resigningSide().has_value());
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
        // Low on time: one soft tick-tock for a human player, the first time under 10 s.
        if (hasClock && controller_->isClockRunning(c) && controller_->setup().isHuman(c) && ms < 10000
            && !lowTimeWarned_[c]) {
            lowTimeWarned_[c] = true;
            sound_->play(sound::Sound::LowTime);
        }
        bool active = live && game.position().sideToMove() == c;
        setClock(c == White ? whiteClock_ : blackClock_, controller_->playerName(c),
                 hasClock ? formatClock(ms) : QStringLiteral("–"), active, hasClock && ms < 10000);
    }
}

void MainWindow::showNewGameDialog()
{
    NewGameDialog dlg(engineStore_.engines(), this);
    // Offer the shown position as the start, preselected right after Paste FEN.
    const Game &g = controller_->game();
    dlg.offerPosition(g.positionAt(controller_->viewPly()),
                      g.plyCount() == 0 && g.startPosition().fen() != Position::StartFen);
    if (dlg.exec() != QDialog::Accepted)
        return;
    startGame(dlg.setup(), dlg.viewerColor());
}

void MainWindow::startGame(const GameSetup &setup, Color viewer)
{
    debug_->clear();
    tree_->clear();
    shownPly_ = -1;
    if (matchRunning_ && !startingMatchGame_)
        stopMatch("Match stopped: another game was started.");
    setFlipped(viewer == Black);
    if (isAnalyzing() && (!setup.isHuman(White) || !setup.isHuman(Black))) {
        setAnalysis(false);
        statusBar()->showMessage("Analysis is off while an engine plays.", 6000);
    }
    controller_->newGame(setup);
    updateTitle();
    // One output panel per engine; none for human players.
    bool any = false;
    for (Color c : {White, Black}) {
        const bool engine = !setup.isHuman(c);
        engineOutput_[c]->setVisible(engine);
        if (engine)
            engineOutput_[c]->setEngine(setup.engines[c]->name, c);
        any |= engine;
    }
    noEngineLabel_->setVisible(!any && !isAnalyzing());
}

void MainWindow::showMatchDialog()
{
    MatchDialog dlg(engineStore_.engines(), this);
    if (dlg.exec() == QDialog::Accepted)
        startMatch(dlg.setup());
}

void MainWindow::startMatch(const MatchSetup &setup)
{
    if (matchRunning_)
        stopMatch("Match stopped: a new match was started.");
    match_.emplace(setup);
    matchRunning_ = true;
    ++matchGeneration_;
    stopMatchAction_->setEnabled(true);
    matchDock_->show();
    matchDock_->raise();
    startNextMatchGame();
}

void MainWindow::stopMatch(const QString &why)
{
    if (!matchRunning_)
        return;
    matchRunning_ = false;
    matchGameRunning_ = false;
    ++matchGeneration_;
    stopMatchAction_->setEnabled(false);
    updateMatchPanel(why);
    showMessage(why);
    refreshView();
}

void MainWindow::startNextMatchGame()
{
    if (!matchRunning_ || !match_ || match_->isFinished())
        return;
    startingMatchGame_ = true;
    matchGameRunning_ = true;
    startGame(match_->nextGame(), White);
    startingMatchGame_ = false;
    updateMatchPanel();
    refreshView();
}

void MainWindow::onMatchGameOver()
{
    if (!matchRunning_ || !matchGameRunning_ || !match_)
        return;
    matchGameRunning_ = false;
    const Game &g = controller_->game();
    if (g.result() == Result::Unfinished) {
        stopMatch(QStringLiteral("Match stopped after %1 of %2 games.").arg(match_->played()).arg(match_->setup().games));
        return;
    }
    match_->record(g.result(), g.termination(), g.plyCount());
    if (match_->isFinished()) {
        matchRunning_ = false;
        stopMatchAction_->setEnabled(false);
        const QString summary = QStringLiteral("Match over: %1 %2 - %3 %4 (+%5 =%6 -%7), Elo %8")
                                    .arg(match_->name(0)).arg(match_->points())
                                    .arg(match_->played() - match_->points()).arg(match_->name(1))
                                    .arg(match_->wins()).arg(match_->draws()).arg(match_->losses())
                                    .arg(match_->elo().text());
        updateMatchPanel(summary);
        showMessage(summary);
        refreshView();
        return;
    }
    updateMatchPanel(QStringLiteral("Next game in a moment (%1 of %2 played)").arg(match_->played()).arg(match_->setup().games));
    const int generation = matchGeneration_;
    QTimer::singleShot(matchPauseMs_, this, [this, generation] {
        if (generation == matchGeneration_)
            startNextMatchGame();
    });
}

void MainWindow::updateMatchPanel(const QString &state)
{
    if (match_)
        matchWidget_->show(*match_, matchGameRunning_, state);
}

bool MainWindow::engineIsPlaying() const
{
    const GameSetup &s = controller_->setup();
    return controller_->isRunning() && !controller_->game().isOver() && (!s.isHuman(White) || !s.isHuman(Black));
}

std::optional<EngineConfig> MainWindow::analysisEngine() const
{
    const auto &list = engineStore_.engines();
    const QString chosen = QSettings().value("analysis/engine").toString();
    for (const EngineConfig &e : list)
        if (e.name == chosen)
            return e;
    for (const EngineConfig &e : list)
        if (e.name == "VerXhess")
            return e;
    if (!list.isEmpty())
        return list.first();
    return std::nullopt;
}

void MainWindow::chooseAnalysisEngine(const QString &name)
{
    QSettings().setValue("analysis/engine", name);
    if (isAnalyzing()) {  // switch at once
        setAnalysis(false);
        setAnalysis(true);
    }
}

void MainWindow::fillAnalysisEngineMenu(QMenu *menu)
{
    menu->clear();
    const auto current = analysisEngine();
    if (engineStore_.engines().isEmpty()) {
        menu->addAction("No engines yet (Engines -> Manage engines)")->setEnabled(false);
        return;
    }
    for (const EngineConfig &e : engineStore_.engines()) {
        QAction *a = menu->addAction(e.name, this, [this, name = e.name] { chooseAnalysisEngine(name); });
        a->setCheckable(true);
        const bool chosen = current && current->name == e.name;
        a->setChecked(chosen);
        QFont f = a->font();
        f.setBold(chosen);  // check marks are hard to see in some styles
        a->setFont(f);
    }
}

bool MainWindow::isAnalyzing() const
{
    return analyzer_ && analyzer_->isRunning();
}

bool MainWindow::setAnalysis(bool on)
{
    auto syncAction = [this] {
        if (analyzeAction_) {
            QSignalBlocker block(analyzeAction_);
            analyzeAction_->setChecked(isAnalyzing());
        }
    };
    if (on == isAnalyzing()) {
        syncAction();
        return true;
    }
    if (!on) {
        analyzer_->stop();
        analysisOutput_->hide();
        board_->setHintMove(Move());
        analysisEval_.reset();
        bool any = false;
        for (Color c : {White, Black})
            any |= !engineOutput_[c]->isHidden();
        noEngineLabel_->setVisible(!any);
        syncAction();
        refreshView();
        return true;
    }
    if (engineIsPlaying()) {
        showMessage("Analysis works when no engine is playing: after the game, in a loaded game, or in You vs You.");
        syncAction();
        return false;
    }
    const auto engine = analysisEngine();
    if (!engine) {
        showMessage("Analysis needs an engine: add one in Engines -> Manage engines.");
        syncAction();
        return false;
    }
    QMap<QString, QString> overrides;
    analysisTreeOn_ = !treeDock_->isHidden();
    if (analysisTreeOn_)
        overrides.insert("ShowTree", "true");
    analyzer_->start(*engine, overrides);
    analysisOutput_->setTitle("Analysis · " + engine->name);
    analysisOutput_->show();
    noEngineLabel_->hide();
    analysisEval_.reset();
    syncAction();
    refreshView();  // sends the shown position
    return true;
}

void MainWindow::onAnalysisInfo(const SearchInfo &info)
{
    const Position &root = analyzer_->position();
    if (info.string.startsWith(SearchTree::Prefix)) {
        if (auto t = SearchTree::parse(info.string))
            tree_->setTree(*t, root, "Analysis · " + analyzer_->engineName());
        return;
    }
    analysisOutput_->addInfo(info, root, analyzer_->searchId());
    if (!info.hasScore || info.pv.isEmpty() || info.lowerbound || info.upperbound)
        return;
    analysisEval_ = Evaluation::fromInfo(info, root.sideToMove());
    analysisEvalId_ = analyzer_->searchId();
    evalBar_->setEvaluation(analysisEval_);
    const Move best = Move::fromUci(info.pv.first().toStdString());
    board_->setHintMove(hintAction_ && hintAction_->isChecked() && root.isLegal(best) ? best : Move());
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
    if (info.string.startsWith(SearchTree::Prefix)) {
        if (auto t = SearchTree::parse(info.string))
            tree_->setTree(*t, game.position(), controller_->playerName(Color(side)));
        return;
    }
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

void MainWindow::loadPgn()
{
    QSettings st;
    QString dir = st.value("pgn/lastDir", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
    if (!QDir(dir).exists())
        dir = QDir::homePath();
    const QString path = QFileDialog::getOpenFileName(this, "Load PGN", dir, "PGN files (*.pgn);;All files (*)");
    if (path.isEmpty())
        return;
    st.setValue("pgn/lastDir", QFileInfo(path).absolutePath());
    loadPgnFile(path);
}

bool MainWindow::loadPgnFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        showMessage("Could not open " + path + ": " + f.errorString());
        return false;
    }
    const std::string text = f.readAll().toStdString();
    std::vector<PgnGame> games;
    std::string error;
    const bool ok = readPgn(text, games, &error);
    if (games.empty()) {
        showMessage("No game could be read from " + QFileInfo(path).fileName()
                    + (error.empty() ? QString() : ": " + QString::fromStdString(error)));
        return false;
    }
    int index = 0;
    if (games.size() > 1) {
        // Newest last in auto-saved files, so offer the last game first.
        QStringList items;
        for (size_t i = 0; i < games.size(); ++i) {
            const PgnGame &g = games[i];
            items << QStringLiteral("%1.  %2 – %3   %4   %5 moves   %6")
                         .arg(i + 1)
                         .arg(QString::fromStdString(g.tag("White")), QString::fromStdString(g.tag("Black")),
                              QString::fromStdString(resultString(g.game.result())))
                         .arg((g.game.plyCount() + 1) / 2)
                         .arg(QString::fromStdString(g.tag("Date")));
        }
        bool chosen = false;
        const QString item = QInputDialog::getItem(this, "Load PGN",
                                                   QStringLiteral("%1 games in %2:").arg(games.size()).arg(QFileInfo(path).fileName()),
                                                   items, int(items.size()) - 1, false, &chosen);
        if (!chosen)
            return false;
        index = int(items.indexOf(item));
    }
    if (matchRunning_)
        stopMatch("Match stopped: a game was loaded.");
    shownPly_ = -1;  // before loading: the load itself refreshes the board, without sliding
    controller_->loadGame(games[index]);
    showLoadedGame();
    QString msg = "Loaded " + QFileInfo(path).fileName();
    if (!ok)  // a bad game further on; the ones before it are fine
        msg += "  (stopped reading at a later game: " + QString::fromStdString(error) + ")";
    statusBar()->showMessage(msg, 8000);
    return true;
}

void MainWindow::showLoadedGame()
{
    debug_->clear();
    tree_->clear();
    for (EngineOutputWidget *w : engineOutput_)
        w->setVisible(false);
    noEngineLabel_->setVisible(true);
    updateTitle();
}

bool MainWindow::pasteFen(const QString &text, bool askAnarchy)
{
    Position pos;
    const QString fen = text.simplified();
    if (fen.isEmpty() || !pos.setFen(fen.toStdString())) {
        showMessage("The clipboard does not hold a valid FEN: " + fen.left(100));
        return false;
    }
    GameSetup s;
    s.start = pos;
    if (const std::string problem = pos.problem(); !problem.empty()) {
        if (askAnarchy
            && QMessageBox::question(this, "Paste FEN",
                                     QStringLiteral("This position is not legal chess:\n%1.\n\n"
                                                    "Play it in anarchy mode?")
                                         .arg(QString::fromStdString(problem)))
                   != QMessageBox::Yes)
            return false;
        s.anarchy = true;
    }
    // You vs You from there; New game offers it as the start for an engine game.
    startGame(s, board_->isFlipped() ? Black : White);
    statusBar()->showMessage("Position set up. Game → New game can start an engine game from it.", 8000);
    return true;
}

void MainWindow::autoSave()
{
    const Game &g = controller_->game();
    // A game without moves is saved only if it has a result (e.g. lost on an illegal first move).
    if (!autoSaveAction_->isChecked() || controller_->isLoadedGame()
        || (g.plyCount() == 0 && g.result() == Result::Unfinished))
        return;
    QDir().mkpath(QFileInfo(autoSavePath_).absolutePath());
    QFile f(autoSavePath_);
    if (!f.open(QIODevice::Append | QIODevice::Text)) {
        showMessage("Could not save the game automatically: " + f.errorString());
        return;
    }
    f.write(controller_->pgnText().toUtf8());
}

void MainWindow::updateTitle()
{
    if (controller_->mode() == GameController::Mode::HumanVsHuman && !controller_->isLoadedGame())
        setWindowTitle("VerXgine");
    else
        setWindowTitle(QStringLiteral("%1 vs %2 — VerXgine")
                           .arg(controller_->playerName(White), controller_->playerName(Black)));
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    const Game &g = controller_->game();
    if (controller_->isRunning() && g.plyCount() > 0) {
        const QString text = autoSaveAction_->isChecked()
                                 ? "A game is running. Quit anyway? It is saved as unfinished."
                                 : "A game is running and will be lost. Quit anyway?";
        if (QMessageBox::question(this, "Quit VerXgine", text) != QMessageBox::Yes) {
            e->ignore();
            return;
        }
    }
    controller_->stopGame();  // ends engine processes and auto-saves
    // The window layout is saved only from a real screen: an offscreen run (--screenshot,
    // checks) has a fake 800x600 screen and would overwrite the user's size and docks.
    if (QGuiApplication::platformName() != QLatin1String("offscreen")) {
        QSettings st;
        st.setValue("window/geometry", saveGeometry());
        st.setValue("window/state", saveState());
    }
    e->accept();
}

// Dropping on the window: a .pgn file is loaded, a folder of pieces becomes a piece set.
void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile()
            && (u.toLocalFile().endsWith(".pgn", Qt::CaseInsensitive) || QFileInfo(u.toLocalFile()).isDir())) {
            e->acceptProposedAction();
            return;
        }
}

void MainWindow::dropEvent(QDropEvent *e)
{
    for (const QUrl &u : e->mimeData()->urls()) {
        if (!u.isLocalFile())
            continue;
        const QString path = u.toLocalFile();
        if (path.endsWith(".pgn", Qt::CaseInsensitive)) {
            loadPgnFile(path);
            return;
        }
        if (QFileInfo(path).isDir()) {
            addPieceSet(path);
            return;
        }
    }
}

void MainWindow::choosePieceSet(const QString &id)
{
    board_->setPieceSet(PieceSet::byId(id));
    QSettings().setValue("look/pieces", board_->pieceSet().id);
}

void MainWindow::chooseBoardTheme(const QString &id)
{
    board_->setBoardTheme(BoardTheme::byId(id));
    QSettings().setValue("look/board", board_->boardTheme().id);
}

bool MainWindow::addPieceSet(const QString &dir)
{
    QString error;
    const auto set = PieceSet::import(dir, &error);
    if (!set) {
        showMessage("Could not add the piece set from " + QDir(dir).dirName() + ": " + error);
        return false;
    }
    choosePieceSet(set->id);
    statusBar()->showMessage("Added piece set \"" + set->name + "\" (in " + PieceSet::userDirectory() + ")", 8000);
    return true;
}

// With an icon, the menu shows no check mark: the chosen entry is bold, its icon framed (theme.cpp).
static void markChosen(QAction *a)
{
    QFont f = a->font();
    f.setBold(a->isChecked());
    a->setFont(f);
}

void MainWindow::fillPiecesMenu(QMenu *menu)
{
    menu->clear();
    auto *group = new QActionGroup(menu);
    auto addSets = [&](const QList<PieceSet> &sets) {
        for (const PieceSet &set : sets) {
            // The white knight as a preview, drawn the same way the board draws it.
            QPixmap icon(40, 40);
            icon.fill(Qt::transparent);
            {
                QPainter p(&icon);
                const QString file = set.file(makePiece(White, Knight));
                if (file.endsWith(".svg", Qt::CaseInsensitive)) {
                    QSvgRenderer r(file);
                    r.setAspectRatioMode(Qt::KeepAspectRatio);
                    r.render(&p);
                } else {
                    p.drawImage(QRect(0, 0, 40, 40), QImage(file).scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                }
            }
            QAction *a = menu->addAction(QIcon(icon), set.name);
            a->setToolTip(set.own ? set.file(makePiece(White, King)) : set.credit);
            a->setCheckable(true);
            a->setChecked(set.id == board_->pieceSet().id);
            markChosen(a);
            a->setActionGroup(group);
            const QString id = set.id;
            connect(a, &QAction::triggered, this, [this, id] { choosePieceSet(id); });
        }
    };
    addSets(PieceSet::builtIn());
    if (const QList<PieceSet> own = PieceSet::ownSets(); !own.isEmpty()) {
        menu->addSection("Own sets");
        addSets(own);
    }
    menu->addSeparator();
    menu->addAction("&Add piece set from folder...", this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, "Folder with 12 piece images (SVG or PNG)",
                                                              QDir::homePath());
        if (!dir.isEmpty())
            addPieceSet(dir);
    });
    menu->addAction("&Open own sets folder", this, [] {
        QDir().mkpath(PieceSet::userDirectory());
        QDesktopServices::openUrl(QUrl::fromLocalFile(PieceSet::userDirectory()));
    });
    menu->setToolTipsVisible(true);
}

void MainWindow::fillBoardMenu(QMenu *menu)
{
    menu->clear();
    auto *group = new QActionGroup(menu);
    for (const BoardTheme &t : BoardTheme::all()) {
        // A 2x2 corner of the board as the icon.
        QPixmap icon(32, 32);
        QPainter p(&icon);
        p.fillRect(0, 0, 16, 16, t.light);
        p.fillRect(16, 16, 16, 16, t.light);
        p.fillRect(16, 0, 16, 16, t.dark);
        p.fillRect(0, 16, 16, 16, t.dark);
        p.end();
        QAction *a = menu->addAction(QIcon(icon), t.name);
        a->setCheckable(true);
        a->setChecked(t.id == board_->boardTheme().id);
        markChosen(a);
        a->setActionGroup(group);
        const QString id = t.id;
        connect(a, &QAction::triggered, this, [this, id] { chooseBoardTheme(id); });
    }
}

void MainWindow::showSoundFolder()
{
    const QString dir = SoundPlayer::userDirectory();
    QDialog dlg(this);
    dlg.setWindowTitle("Own sounds");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 20, 20, 16);
    auto *text = new QLabel;
    text->setTextFormat(Qt::RichText);
    text->setWordWrap(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto refresh = [this, text, dir] {
        QString rows;
        for (sound::Sound s : sound::AllSounds) {
            const bool own = sound_->isCustom(s);
            rows += QStringLiteral("<tr><td style='padding-right:16px'><b>%1</b></td><td style='color:%2'>%3</td></tr>")
                        .arg(sound::name(s), own ? theme::Cyan.name() : theme::TextDim.name(),
                             sound_->origin(s).toHtmlEscaped());
        }
        text->setText(QStringLiteral(
                          "<p>Put sound files in<br><b style='color:%1'>%2</b></p>"
                          "<p>named after the sound, e.g. <b>move.wav</b> or <b>capture.ogg</b> "
                          "(.wav, .ogg, .mp3, .flac, .opus; .wav plays with the least delay). "
                          "A file there replaces the built-in sound; delete it to get the built-in one back.</p>"
                          "<table>%3</table>")
                          .arg(theme::Orange.name(), dir.toHtmlEscaped(), rows));
    };
    refresh();
    v->addWidget(text);
    auto *buttons = new QHBoxLayout;
    auto *open = new QPushButton("Open folder");
    auto *exportBuiltIn = new QPushButton("Copy built-in sounds there");
    exportBuiltIn->setToolTip("Writes the built-in sounds into a \"built-in\" subfolder, as a start for your own");
    auto *reload = new QPushButton("Reload");
    auto *close = new QPushButton("Close");
    for (QPushButton *b : {open, exportBuiltIn, reload})
        buttons->addWidget(b);
    buttons->addStretch(1);
    buttons->addWidget(close);
    v->addLayout(buttons);
    connect(open, &QPushButton::clicked, this, [dir] {
        QDir().mkpath(dir);
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    });
    connect(exportBuiltIn, &QPushButton::clicked, this, [this, dir] {
        QString error;
        if (SoundPlayer::exportBuiltIn(dir + "/built-in", &error))
            statusBar()->showMessage("Built-in sounds written to " + dir + "/built-in", 8000);
        else
            showMessage("Could not write the sounds: " + error);
    });
    connect(reload, &QPushButton::clicked, this, [this, refresh] {
        sound_->reload();
        refresh();
    });
    connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

void MainWindow::showShortcuts()
{
    struct Row { const char *keys, *what; };
    static const Row rows[] = {
        {"Ctrl+N", "New game"},            {"Ctrl+.", "Stop game"},
        {"Ctrl+R", "Resign"},              {"Ctrl+S", "Save PGN"},
        {"Ctrl+Shift+C", "Copy PGN"},      {"Ctrl+O", "Load PGN (or drop a .pgn file on the window)"},
        {"Ctrl+Alt+C", "Copy FEN of the shown position"}, {"Ctrl+Alt+V", "Paste FEN"},
        {"← →", "Previous / next move"},  {"Home End", "Start / last move"},
        {"Ctrl+F", "Flip board"},          {"Ctrl+D", "Engine debug panel"},
        {"Ctrl+T", "Search tree panel (VerXhess)"}, {"Ctrl+M", "Sounds on/off"},
        {"Ctrl+L", "Analyze the shown position (on/off)"},
        {"Ctrl+Shift+N", "New match between two engines"},
        {"Ctrl+E", "Manage engines"},      {"F1", "This list"},
        {"Ctrl+Q", "Quit"},
    };
    QString html = "<table cellspacing='0' cellpadding='4'>";
    for (const Row &r : rows)
        html += QStringLiteral("<tr><td style='color:%1; font-weight:bold; padding-right:18px'>%2</td><td>%3</td></tr>")
                    .arg(theme::Cyan.name(), QString(r.keys).toHtmlEscaped(), QString(r.what).toHtmlEscaped());
    html += "</table><p style='color:#a8a8a8'>Moves: click a piece then a square, or drag it.<br>"
            "Click a move in the list to see that position.<br>"
            "Right-drag: arrow, right click: ring (Shift red, Ctrl yellow, Alt cyan).</p>";
    QMessageBox box(this);
    box.setWindowTitle("Keyboard shortcuts");
    box.setTextFormat(Qt::RichText);
    box.setText(html);
    box.exec();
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
        "<p style='color:#a8a8a8'>Pieces: Colin M.L. Burnett (GPL-2.0-or-later), Alexis Luengas (Apache-2.0),<br>"
        "Maurizio Monge (MIT), flugsio (CC-BY-SA-4.0)<br>"
        "Sounds: PyChess (GPL-3.0-or-later)<br>"
        "Details: resources/pieces/README.md, resources/sounds/LICENSE.md</p>")
                                .arg(QApplication::applicationVersion()));
    text->setAlignment(Qt::AlignCenter);
    v->addWidget(text);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    v->addWidget(buttons);
    dlg.exec();
}
