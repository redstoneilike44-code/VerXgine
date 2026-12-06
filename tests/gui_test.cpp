// GUI tests: real mouse events on the board widget, wired to a GameController
// the same way the main window does it. Runs offscreen.
// Set VERXGINE_SHOT_DIR=/some/dir to also save screenshots of interesting states.
#include "game/gamecontroller.h"
#include "ui/boardwidget.h"
#include "ui/enginedebugwidget.h"
#include "ui/evalbar.h"
#include "ui/mainwindow.h"
#include "ui/newgamedialog.h"
#include "ui/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QTest>

using namespace chess;

class GuiTest : public QObject {
    Q_OBJECT

    // The board is 400x400, so each square is 50 px and a1 is bottom-left.
    static QPoint center(const char *square)
    {
        Square s = parseSquare(square);
        return {fileOf(s) * 50 + 25, (7 - rankOf(s)) * 50 + 25};
    }

    void send(QEvent::Type type, QPoint p, Qt::MouseButtons buttons, QWidget *target = nullptr)
    {
        if (!target)
            target = board;
        QMouseEvent e(type, QPointF(p), target->mapToGlobal(QPointF(p)), Qt::LeftButton, buttons,
                      Qt::NoModifier);
        QApplication::sendEvent(target, &e);
    }
    void click(const char *sq)
    {
        send(QEvent::MouseButtonPress, center(sq), Qt::LeftButton);
        send(QEvent::MouseButtonRelease, center(sq), Qt::NoButton);
    }
    void drag(const char *from, const char *to)
    {
        QPoint a = center(from), b = center(to);
        send(QEvent::MouseButtonPress, a, Qt::LeftButton);
        send(QEvent::MouseMove, (a + b) / 2, Qt::LeftButton);
        send(QEvent::MouseMove, b, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, b, Qt::NoButton);
    }
    void shot(const QString &name, QWidget *w)
    {
        QString dir = qEnvironmentVariable("VERXGINE_SHOT_DIR");
        if (!dir.isEmpty())
            w->grab().save(dir + "/" + name + ".png");
    }
    QString lastSan() const
    {
        const auto &moves = controller->game().moves();
        return moves.empty() ? QString() : QString::fromStdString(moves.back().san);
    }

    GameController *controller = nullptr;
    BoardWidget *board = nullptr;

    void setUpGame(const char *fen = Position::StartFen)
    {
        Position p;
        QVERIFY(p.setFen(fen));
        controller->newGame(p);
    }

private slots:
    void init()
    {
        controller = new GameController;
        board = new BoardWidget;
        board->setFixedSize(400, 400);
        // Same wiring as MainWindow::refreshView, reduced to what the board needs.
        connect(board, &BoardWidget::moveChosen, controller, &GameController::playHumanMove);
        connect(controller, &GameController::viewChanged, board, [this] {
            const Game &g = controller->game();
            int ply = controller->viewPly();
            board->setPosition(g.positionAt(ply));
            board->setLastMove(ply ? g.moves()[ply - 1].move : Move());
            board->setAllowedMoves(controller->humanMoves());
        });
        board->show();
        setUpGame();
    }
    void cleanup()
    {
        delete board;
        delete controller;
    }

    void clickClickMove()
    {
        click("e2");
        QCOMPARE(controller->game().plyCount(), 0);
        click("e4");
        QCOMPARE(lastSan(), QString("e4"));
    }

    void dragMove()
    {
        drag("g1", "f3");
        QCOMPARE(lastSan(), QString("Nf3"));
    }

    void illegalTargetsAreIgnored()
    {
        click("e2");
        click("e5");  // not a legal target: deselects, no move
        click("e4");  // nothing selected, so this does nothing either
        QCOMPARE(controller->game().plyCount(), 0);
        drag("d2", "d5");  // illegal drop: piece snaps back
        QCOMPARE(controller->game().plyCount(), 0);
        click("e7");  // black piece, white to move
        click("e5");
        QCOMPARE(controller->game().plyCount(), 0);
    }

    void reselectAnotherPiece()
    {
        click("e2");
        click("g1");  // switch to the knight
        click("f3");
        QCOMPARE(lastSan(), QString("Nf3"));
    }

    void promotionPicker()
    {
        setUpGame("8/P6k/8/8/8/8/8/K7 w - - 0 1");
        click("a7");
        click("a8");
        QCOMPARE(controller->game().plyCount(), 0);  // picker is open, nothing played yet
        shot("promotion", board);
        click("a7");  // second picker square (a8, a7, a6, a5) = knight
        QCOMPARE(lastSan(), QString("a8=N"));
    }

    void promotionPickerCancel()
    {
        setUpGame("8/P6k/8/8/8/8/8/K7 w - - 0 1");
        drag("a7", "a8");
        click("h1");  // outside the picker: cancel
        QCOMPARE(controller->game().plyCount(), 0);
        drag("a7", "a8");
        click("a8");  // queen
        QCOMPARE(lastSan(), QString("a8=Q"));
    }

    void flippedBoard()
    {
        board->setFlipped(true);
        // With the board flipped, the square under the a1 pixel position is h8.
        click("d7");  // pixel position of d7 when not flipped = e2 when flipped
        click("d5");  // = e4
        QCOMPARE(lastSan(), QString("e4"));
    }

    void gameOverLocksBoard()
    {
        for (auto [a, b] : {std::pair{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}})
            drag(a, b);
        QVERIFY(controller->game().termination() == Termination::Checkmate);
        QCOMPARE(controller->statusText(), QString("0-1  ·  Black wins by checkmate"));
        QVERIFY(controller->humanMoves().empty());
    }

    void browsingIsReadOnly()
    {
        drag("e2", "e4");
        drag("e7", "e5");
        controller->setViewPly(1);
        QVERIFY(controller->humanMoves().empty());
        drag("g8", "f6");
        QCOMPARE(controller->game().plyCount(), 2);
        controller->setViewPly(2);
        drag("g1", "f3");
        QCOMPARE(lastSan(), QString("Nf3"));
    }

    // Last move: translucent yellow over both squares, no frame, grey showing through.
    void lastMoveHighlight()
    {
        drag("g1", "f3");  // g1 is a dark square, f3 a light one
        QImage img = board->grab().toImage();
        auto blend = [](const QColor &square) {
            const QColor &t = theme::LastMove;
            qreal a = t.alphaF();
            return QColor(qRound(t.red() * a + square.red() * (1 - a)),
                          qRound(t.green() * a + square.green() * (1 - a)),
                          qRound(t.blue() * a + square.blue() * (1 - a)));
        };
        auto near = [](QColor a, QColor b) {
            return qAbs(a.red() - b.red()) <= 3 && qAbs(a.green() - b.green()) <= 3
                && qAbs(a.blue() - b.blue()) <= 3;
        };
        auto pixel = [&](const char *square, int dx, int dy) {
            QPoint c = center(square);
            return img.pixelColor(c.x() - 25 + dx, c.y() - 25 + dy);
        };
        const QColor dark = blend(theme::DarkSquare), light = blend(theme::LightSquare);
        QVERIFY(dark != light);  // the square colors still show through
        // Corner pixels (where a frame would be) and inner pixels must both be the tint.
        for (auto [dx, dy] : {std::pair{1, 1}, {5, 5}, {48, 48}, {10, 40}}) {
            QVERIFY2(near(pixel("g1", dx, dy), dark), qPrintable(pixel("g1", dx, dy).name()));
            QVERIFY2(near(pixel("f3", dx, dy), light), qPrintable(pixel("f3", dx, dy).name()));
        }
        // Other squares keep their plain colors.
        QVERIFY(near(pixel("f4", 5, 5), theme::DarkSquare));
        QVERIFY(near(pixel("g3", 5, 5), theme::DarkSquare));
        QVERIFY(near(pixel("d3", 5, 5), theme::LightSquare));
        QVERIFY(near(pixel("g4", 5, 5), theme::LightSquare));
        QVERIFY(near(pixel("h3", 5, 5), theme::LightSquare));
        shot("lastmove", board);
    }

    void newGameDialog()
    {
        QList<EngineConfig> engines{{"VerXhess", "/bin/true", {}, {}, {}}, {"Stockfish", "/bin/true", {}, {}, {}}};
        NewGameDialog dlg(engines);
        dlg.show();
        // Pick You vs Engine, Black, fixed time, through the real widgets.
        for (QRadioButton *b : dlg.findChildren<QRadioButton *>()) {
            if (b->text().startsWith("You vs Engine") || b->text().startsWith("Fixed time"))
                b->setChecked(true);
        }
        auto combos = dlg.findChildren<QComboBox *>();
        for (QComboBox *c : combos)
            if (c->findText("Random") >= 0)
                c->setCurrentIndex(1);  // Black
        shot("newgame", &dlg);
        GameSetup s = dlg.setup();
        QVERIFY(s.isHuman(Black));
        QVERIFY(!s.isHuman(White));
        QVERIFY(s.timeControl.type == TimeControl::Type::MoveTime);
        // "No clock" is not allowed with an engine.
        for (QRadioButton *b : dlg.findChildren<QRadioButton *>())
            if (b->text() == "No clock")
                QVERIFY(!b->isEnabled());
    }

    void engineGameScreenshot()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));  // first run: detects installed engines
        w.resize(1280, 860);
        w.show();
        std::optional<EngineConfig> vx;
        for (const EngineConfig &e : EngineStore::detectDefaults())
            if (e.name == "VerXhess")
                vx = e;
        if (!vx)
            QSKIP("VerXhess not installed");
        GameSetup s;
        s.engines[Black] = vx;
        s.timeControl = TimeControl::clock(20000, 100);  // fast, so the test stays quick
        GameController *c = w.controller();
        c->newGame(s);
        QTRY_VERIFY_WITH_TIMEOUT(!c->isStartingEngines(), 10000);
        for (const char *m : {"e2e4", "g1f3", "f1c4"}) {
            QTRY_VERIFY_WITH_TIMEOUT(!c->humanMoves().empty(), 15000);
            QVERIFY(c->playHumanMove(Move::fromUci(m)) || c->playHumanMove(Move::fromUci("d2d4")));
        }
        QTRY_COMPARE_WITH_TIMEOUT(c->game().plyCount(), 6, 15000);
        QTest::qWait(300);
        auto *debug = w.findChild<QPlainTextEdit *>();
        QVERIFY(debug);
        shot("enginegame", &w);
    }

    void engineVsEngineWindow()
    {
        std::optional<EngineConfig> vx, sf;
        for (const EngineConfig &e : EngineStore::detectDefaults()) {
            if (e.name == "VerXhess") vx = e;
            if (e.name == "Stockfish") sf = e;
        }
        if (!vx || !sf)
            QSKIP("needs VerXhess and Stockfish");
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        w.resize(1280, 860);
        w.show();
        GameSetup s;
        s.engines[White] = vx;
        s.engines[Black] = sf;
        s.timeControl = TimeControl::clock(30000, 100);
        w.startGame(s, White);
        GameController *c = w.controller();
        QTRY_VERIFY_WITH_TIMEOUT(c->game().plyCount() >= 12 || c->game().isOver(), 40000);
        QTest::qWait(300);  // let the debug panel flush
        shot("eve", &w);

        auto *debug = w.findChild<EngineDebugWidget *>();
        QVERIFY(debug);
        const QString log = debug->plainText();
        QVERIFY(log.contains("> W VerXhess  go wtime"));
        QVERIFY(log.contains("< B Stockfish  bestmove"));

        // Browsing back shows the evaluation of that moment, not the live one.
        c->setViewPly(6);
        w.setFlipped(true);
        QTest::qWait(50);
        shot("eve_flipped_browsing", &w);
        c->stopGame();
    }

    void mainWindowScreenshot()
    {
        QTemporaryDir tmp;  // keep the real ~/.config/verxgine/engines.json out of tests
        MainWindow w(tmp.filePath("engines.json"));
        w.resize(1280, 860);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *b = w.findChild<BoardWidget *>();
        QVERIFY(b);
        // Play a few moves through the real board, then select a piece, for the screenshot.
        QRect r = b->rect();
        int side = (qMin(r.width(), r.height()) / 8) * 8, sq = side / 8;
        QPoint origin((r.width() - side) / 2, (r.height() - side) / 2);
        auto at = [&](const char *name) {
            Square s = parseSquare(name);
            return origin + QPoint(fileOf(s) * sq + sq / 2, (7 - rankOf(s)) * sq + sq / 2);
        };
        auto press = [&](const char *name) {
            send(QEvent::MouseButtonPress, at(name), Qt::LeftButton, b);
            send(QEvent::MouseButtonRelease, at(name), Qt::NoButton, b);
        };
        for (const char *m : {"e2", "e4", "e7", "e5", "g1", "f3", "b8", "c6", "f1", "c4", "g8", "f6",
                              "f3", "g5", "d7", "d5", "e4", "d5", "f6", "d5", "g5", "f7", "e8", "f7",
                              "d1", "f3"})
            press(m);
        press("f7");  // Black is in check: select the king to show its legal squares
        shot("mainwindow", &w);
        auto *c = w.findChild<GameController *>();
        QVERIFY(c);
        QCOMPARE(c->game().plyCount(), 13);
        QVERIFY(c->game().position().inCheck());

        // Game -> Copy PGN puts the game on the clipboard.
        QAction *copy = nullptr;
        for (QAction *a : w.findChildren<QAction *>())
            if (a->text() == "Cop&y PGN")
                copy = a;
        QVERIFY(copy);
        copy->trigger();
        const QString clip = QApplication::clipboard()->text();
        QVERIFY2(clip.contains("6. Nxf7 Kxf7 7. Qf3+ *"), qPrintable(clip));
    }

    void savePgnFile()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        for (const char *m : {"e2e4", "e7e5"})
            QVERIFY(w.controller()->playHumanMove(Move::fromUci(m)));
        // The file dialog is interactive, so the test calls the writer behind it.
        QString error;
        const QString path = tmp.filePath("game.pgn");
        QVERIFY(w.saveGameTo(path, &error));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(f.readAll());
        QVERIFY(text.contains("[Event \"VerXgine game\"]"));
        QVERIFY(text.contains("1. e4 e5 *"));
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    theme::apply(app);
    GuiTest t;
    return QTest::qExec(&t, argc, argv);
}

#include "gui_test.moc"
