#include "ui/mainwindow.h"
#include "game/gamecontroller.h"
#include "ui/boardwidget.h"
#include "chess/san.h"
#include "ui/movelistwidget.h"
#include "ui/newgamedialog.h"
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

// "+0.35", "-1.20", "#5", "#-3": from White's point of view.
QString formatScore(const SearchInfo &info, Color mover)
{
    if (!info.hasScore)
        return "?";
    int v = mover == White ? info.score : -info.score;
    if (info.mate)
        return QStringLiteral("#%1").arg(v);
    return QString::asprintf("%+.2f", v / 100.0);
}

QString formatNodes(qint64 n)
{
    if (n < 0)
        return "-";
    if (n >= 10'000'000)
        return QString::number(n / 1'000'000) + "M";
    if (n >= 10'000)
        return QString::number(n / 1000) + "k";
    return QString::number(n);
}

// Converts a UCI principal variation to SAN, stopping at the first move that does not fit.
QString pvToSan(Position pos, const QStringList &pv, int maxMoves = 12)
{
    QStringList out;
    for (const QString &uci : pv) {
        if (out.size() >= maxMoves) {
            out << "…";
            break;
        }
        Move m = Move::fromUci(uci.toStdString());
        if (m.isNull() || !pos.isLegal(m))
            break;
        out << QString::fromStdString(toSan(pos, m));
        pos.makeMove(m);
    }
    return out.join(' ');
}

} // namespace

MainWindow::MainWindow(const QString &engineStorePath, QWidget *parent)
    : QMainWindow(parent), engineStore_(engineStorePath)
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
    debugLog_->setMaximumBlockCount(20000);  // engine games produce a lot of lines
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
    connect(controller_, &GameController::engineInfo, this,
            [this](Color side, const SearchInfo &i) { onEngineInfo(side, i); });
    connect(controller_, &GameController::engineLine, this, &MainWindow::onEngineLine);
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
    blackClock_ = makeClock();
    whiteClock_ = makeClock();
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
    game->addAction("&New game...", QKeySequence::New, this, &MainWindow::showNewGameDialog);
    game->addAction("S&top game", QKeySequence(Qt::CTRL | Qt::Key_Period), controller_,
                    &GameController::stopGame);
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
    engineLines_ = {};
    engineOutput_->clear();
    debugLog_->clear();
    board_->setFlipped(dlg.viewerColor() == Black);
    controller_->newGame(dlg.setup());
}

void MainWindow::onEngineInfo(int side, const SearchInfo &info)
{
    // Only full search results; "info string" and currmove-only lines are skipped.
    if (info.depth < 0 || info.pv.isEmpty())
        return;
    const Color c = Color(side);
    QString line = QStringLiteral("%1  depth %2  %3  nodes %4\n  %5")
                       .arg(controller_->playerName(c))
                       .arg(info.depth)
                       .arg(formatScore(info, c))
                       .arg(formatNodes(info.nodes))
                       .arg(pvToSan(controller_->game().position(), info.pv));
    engineLines_[c] = line;
    QStringList shown;
    for (Color s : {White, Black})
        if (!engineLines_[s].isEmpty())
            shown << engineLines_[s];
    engineOutput_->setPlainText(shown.join("\n\n"));
}

void MainWindow::onEngineLine(const QString &engine, bool sent, const QString &line)
{
    debugLog_->appendPlainText(QStringLiteral("%1  %2 %3  %4")
                                   .arg(QTime::currentTime().toString("HH:mm:ss.zzz"),
                                        sent ? QStringLiteral(">") : QStringLiteral("<"), engine, line));
}

void MainWindow::showMessage(const QString &text)
{
    statusBar()->showMessage(text, 10000);
    debugLog_->appendPlainText(QStringLiteral("%1  !! %2").arg(QTime::currentTime().toString("HH:mm:ss.zzz"), text));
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
