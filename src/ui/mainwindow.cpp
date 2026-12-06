#include "ui/mainwindow.h"
#include "ui/boardwidget.h"
#include "ui/theme.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QVBoxLayout>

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
    l->setStyleSheet("QLabel { background: #1c1c1c; border: 1px solid #333; border-radius: 4px;"
                     " padding: 6px 12px; color: #ececec; }");
    return l;
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("VerXgine");
    resize(1280, 860);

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

    v->addSpacing(8);
    v->addWidget(sectionTitle("Moves"));
    moveList_ = new QListWidget;
    v->addWidget(moveList_, 3);

    v->addSpacing(8);
    v->addWidget(sectionTitle("Engine output"));
    engineOutput_ = new QPlainTextEdit;
    engineOutput_->setReadOnly(true);
    engineOutput_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    engineOutput_->setPlaceholderText("No engine running.");
    v->addWidget(engineOutput_, 2);
    return panel;
}

void MainWindow::createMenus()
{
    // Entries for later milestones exist now but stay disabled, so the menu layout is final.
    QMenu *game = menuBar()->addMenu("&Game");
    game->addAction("&New game...", QKeySequence::New)->setEnabled(false);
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
