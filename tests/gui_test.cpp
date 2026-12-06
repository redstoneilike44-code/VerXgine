// GUI tests: real mouse events on the board widget, wired to a GameController
// the same way the main window does it. Runs offscreen.
// Set VERXGINE_SHOT_DIR=/some/dir to also save screenshots of interesting states.
#include "chess/pgn.h"
#include "game/gamecontroller.h"
#include "ui/boardwidget.h"
#include "ui/enginedebugwidget.h"
#include "ui/enginemanagerdialog.h"
#include "ui/evalbar.h"
#include "ui/engineoutputwidget.h"
#include "ui/matchdialog.h"
#include "ui/matchwidget.h"
#include "ui/mainwindow.h"
#include "ui/newgamedialog.h"
#include "audio/soundplayer.h"
#include "ui/boardtheme.h"
#include "ui/pieceset.h"
#include "ui/searchtreewidget.h"
#include "chess/san.h"
#include "ui/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QCryptographicHash>
#include <QDir>
#include <QSoundEffect>
#include <QMenu>
#include <QSlider>
#include <QMimeData>
#include <QSettings>
#include <QSvgRenderer>
#include <QPainter>
#include <QDockWidget>
#include <QFile>
#include <QInputDialog>
#include <QMessageBox>
#include <QTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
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

    // Pixels of one kind inside a square of the 400x400 fixture board (50 px squares, White at the bottom).
    static int countIn(const QImage &img, const char *square, bool (*pred)(const QColor &))
    {
        const Square sq = parseSquare(square);
        const QRect r(fileOf(sq) * 50, (7 - rankOf(sq)) * 50, 50, 50);
        int n = 0;
        for (int y = r.top(); y <= r.bottom(); ++y)
            for (int x = r.left(); x <= r.right(); ++x)
                n += pred(img.pixelColor(x, y));
        return n;
    }
    static bool isWhite(const QColor &c) { return c.red() > 250 && c.green() > 250 && c.blue() > 250; }
    static bool isBlack(const QColor &c) { return c.red() < 8 && c.green() < 8 && c.blue() < 8; }
    static bool isYellowish(const QColor &c) { return c.red() > 200 && c.green() > 180 && c.blue() < 140; }
    QImage frame(double t)
    {
        board->freezeAnimation(t);
        return board->grab().toImage();
    }

    // Right-button drag from one square to another (or a right click when they are equal).
    void rightDrag(const char *from, const char *to, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        const QPoint a = center(from), b = center(to);
        auto ev = [&](QEvent::Type type, QPoint p, Qt::MouseButtons buttons) {
            QMouseEvent e(type, QPointF(p), board->mapToGlobal(QPointF(p)), Qt::RightButton, buttons, mods);
            QApplication::sendEvent(board, &e);
        };
        ev(QEvent::MouseButtonPress, a, Qt::RightButton);
        if (a != b)
            ev(QEvent::MouseMove, b, Qt::RightButton);
        ev(QEvent::MouseButtonRelease, b, Qt::NoButton);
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

    // A fake engine that declares one option of every UCI type.
    static QString writeOptionEngine(const QTemporaryDir &tmp)
    {
        const QString path = tmp.filePath("optioneer.sh");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.write("#!/bin/bash\n"
                "while read -r cmd rest; do case \"$cmd\" in\n"
                "  uci) echo 'id name Optioneer 2'\n"
                "       echo 'option name Hash type spin default 16 min 1 max 1024'\n"
                "       echo 'option name Ponder type check default false'\n"
                "       echo 'option name Style type combo default Normal var Solid var Normal var Risky'\n"
                "       echo 'option name Greeting type string default hello'\n"
                "       echo 'option name BookFile type string default <empty>'\n"
                "       echo 'option name Clear Hash type button'\n"
                "       echo uciok ;;\n"
                "  isready) echo readyok ;;\n"
                "  quit) exit 0 ;;\n"
                "esac; done\n");
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        return path;
    }

    // A fake analysis engine: for every "go" it reports one line, g1f3 with White to move,
    // b8c6 with Black; "stop" is answered with a bestmove. Saved as the only engine in `json`.
    static void writeAnalysisEngine(const QTemporaryDir &tmp, const QString &json)
    {
        const QString path = tmp.filePath("analyst.sh");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            qFatal("cannot write %s", qPrintable(path));
        f.write("#!/bin/bash\n"
                "while read -r cmd rest; do case \"$cmd\" in\n"
                "  uci) echo 'id name Analyst'; echo uciok ;;\n"
                "  isready) echo readyok ;;\n"
                "  position) pos=\"$rest\" ;;\n"
                "  go) if [ \"$(echo \"$pos\" | awk '{print $3}')\" = w ]; then\n"
                "        echo 'info depth 7 score cp 42 nodes 5000 time 20 pv g1f3'\n"
                "      else echo 'info depth 7 score cp 30 nodes 5000 time 20 pv b8c6'; fi ;;\n"
                "  stop) echo 'bestmove 0000' ;;\n"
                "  quit) exit 0 ;;\n"
                "esac; done\n");
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        EngineStore store(json);
        store.engines() = {EngineConfig{"Analyst", path, {}, {}, {}}};
        QVERIFY(store.save());
    }

    void offscreenRunsDoNotSaveTheWindowLayout()
    {
        // --screenshot and other offscreen runs have a fake screen: closing must not
        // overwrite the user's saved window size and dock layout.
        QTemporaryDir tmp;
        QSettings().remove("window");
        {
            MainWindow w(tmp.filePath("engines.json"));
            w.show();
            QVERIFY(w.close());
        }
        QVERIFY(!QSettings().contains("window/geometry"));
        QVERIFY(!QSettings().contains("window/state"));
    }

    void analysisMode()
    {
        QTemporaryDir tmp;
        const QString json = tmp.filePath("engines.json");
        writeAnalysisEngine(tmp, json);
        MainWindow w(json);
        GameController *c = w.controller();
        BoardWidget *b = w.board();
        QVERIFY(w.analysisEngine() && w.analysisEngine()->name == "Analyst");
        QVERIFY(w.setAnalysis(true));
        QVERIFY(w.isAnalyzing() && !w.analysisOutput()->isHidden());
        // Start position: g1f3 as the arrow, +0.42 for White.
        QTRY_COMPARE_WITH_TIMEOUT(b->hintMove().from, parseSquare("g1"), 5000);
        QCOMPARE(w.analysisOutput()->lineCount(), 1);
        // Moving on (You vs You by default): the analysis follows, from Black's side now.
        QVERIFY(c->playHumanMove(Move::fromUci("e2e4")));
        QCOMPARE(b->hintMove().from, NoSquare);  // the old arrow is gone at once
        QTRY_COMPARE_WITH_TIMEOUT(b->hintMove().from, parseSquare("b8"), 5000);
        // Browsing back analyzes the earlier position again.
        c->setViewPly(0);
        QTRY_COMPARE_WITH_TIMEOUT(b->hintMove().from, parseSquare("g1"), 5000);
        QCOMPARE(w.analyzer()->position().fen(), std::string(Position::StartFen));
        shot("analysis", &w);

        // A finished position is not sent: the reason shows instead.
        QVERIFY(w.pasteFen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", false));
        QTRY_VERIFY_WITH_TIMEOUT(w.analysisOutput()->summaryText().contains("checkmate"), 5000);
        QCOMPARE(b->hintMove().from, NoSquare);

        // A game with an engine turns analysis off, and it cannot come back while it plays.
        GameSetup s;
        s.engines[Black] = *w.analysisEngine();
        s.timeControl = TimeControl::moveTime(60000);
        w.startGame(s, White);
        QVERIFY(!w.isAnalyzing());
        QVERIFY(!!w.analysisOutput()->isHidden());
        QVERIFY(!w.setAnalysis(true));
        c->stopGame();
        QVERIFY(w.setAnalysis(true));  // after the game it may

        // A loaded game: walk through it with the analysis following.
        QFile f(tmp.filePath("g.pgn"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[White \"A\"]\n[Black \"B\"]\n\n1. e4 e5 2. Nf3 *\n");
        f.close();
        QVERIFY(w.loadPgnFile(f.fileName()));
        QVERIFY(w.isAnalyzing());
        c->setViewPly(2);
        QTRY_COMPARE_WITH_TIMEOUT(b->hintMove().from, parseSquare("g1"), 5000);
        w.stepForward();
        QTRY_COMPARE_WITH_TIMEOUT(b->hintMove().from, parseSquare("b8"), 5000);

        // Off: the arrow and the panel go away; the arrow switch is remembered.
        QVERIFY(w.setAnalysis(false));
        QVERIFY(!w.isAnalyzing() && b->hintMove().isNull() && !!w.analysisOutput()->isHidden());
        QAction *toggle = nullptr;
        for (QAction *a : w.findChildren<QAction *>())
            if (a->text() == "&Analyze")
                toggle = a;
        QVERIFY(toggle && !toggle->isChecked());
        toggle->setChecked(true);  // the menu entry (Ctrl+L) does the same
        QVERIFY(w.isAnalyzing());
        toggle->setChecked(false);
        QVERIFY(!w.isAnalyzing());
    }

    // "Steady" plays 1.Nf3 when it has White; "Wild" always answers with an
    // illegal move and so loses at once. Both are saved as the engines in `json`.
    static void writeMatchEngines(const QTemporaryDir &tmp, const QString &json)
    {
        auto write = [&](const QString &name, const char *onGo) {
            const QString path = tmp.filePath(name + ".sh");
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly))
                qFatal("cannot write %s", qPrintable(path));
            f.write(QByteArray("#!/bin/bash\n"
                               "while read -r cmd rest; do case \"$cmd\" in\n"
                               "  uci) echo 'id name ") + name.toUtf8() + "'; echo uciok ;;\n"
                               "  isready) echo readyok ;;\n"
                               "  go) " + onGo + " ;;\n"
                               "  quit) exit 0 ;;\n"
                               "esac; done\n");
            f.close();
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
            return EngineConfig{name, path, {}, {}, {}};
        };
        EngineStore store(json);
        store.engines() = {write("Steady", "echo 'bestmove g1f3'"), write("Wild", "echo 'bestmove a1a8'"),
                           write("Sleeper", ":")};  // never moves
        QVERIFY(store.save());
    }

    void matchBetweenTwoEngines()
    {
        QTemporaryDir tmp;
        const QString json = tmp.filePath("engines.json");
        writeMatchEngines(tmp, json);
        QFile epd(tmp.filePath("openings.epd"));
        QVERIFY(epd.open(QIODevice::WriteOnly));
        epd.write("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq -\n"
                  "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w KQkq -\n");
        epd.close();
        MainWindow w(json);
        w.setMatchPause(0);
        // The dialog, filled in as a user would.
        EngineStore store(json);
        QVERIFY(store.load());
        MatchDialog dlg(store.engines());
        dlg.setValues(0, 1, 4, "0.1s/move", epd.fileName());
        dlg.accept();
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
        const MatchSetup ms = dlg.setup();
        QCOMPARE(int(ms.openings.size()), 2);
        QCOMPARE(ms.timeControl.type, TimeControl::Type::MoveTime);

        w.startMatch(ms);
        QVERIFY(w.isMatchRunning());
        QVERIFY(!w.matchDock()->isHidden());
        QTRY_VERIFY_WITH_TIMEOUT(!w.isMatchRunning(), 20000);
        const Match &m = *w.match();
        QCOMPARE(m.played(), 4);
        // Steady wins every game: as White after 1.Nf3 Wild's illegal reply, as Black at once.
        QCOMPARE(m.wins(), 4);
        for (int g = 0; g < 4; ++g) {
            QCOMPARE(m.records()[g].white, g % 2);
            QCOMPARE(m.records()[g].opening, g / 2);
            QCOMPARE(m.records()[g].termination, Termination::IllegalMove);
        }
        QCOMPARE(w.matchWidget()->rowCount(), 4);
        QVERIFY(w.matchWidget()->scoreText().contains("+4"));
        shot("match", &w);
        // Every game was saved, tagged with the match and its round.
        QFile saved(w.autoSavePath());
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QString pgn = QString::fromUtf8(saved.readAll());
        QCOMPARE(pgn.count("[Event \"VerXgine match\"]"), 4);
        QVERIFY(pgn.contains("[Round \"4\"]"));
        QVERIFY(pgn.contains("[White \"Wild\"]"));

        // Stopping a game ends the match; the stopped game does not count.
        MatchSetup slow = ms;
        slow.engines = {store.engines()[2], store.engines()[0]};  // Sleeper thinks forever as White
        slow.openings.clear();
        w.startMatch(slow);
        QTRY_VERIFY_WITH_TIMEOUT(w.controller()->isRunning() && !w.controller()->isStartingEngines(), 5000);
        w.controller()->stopGame();
        QVERIFY(!w.isMatchRunning());
        QCOMPARE(w.match()->played(), 0);
        // Starting another game also ends a match.
        w.startMatch(slow);
        QVERIFY(w.isMatchRunning());
        w.startGame(GameSetup(), White);
        QVERIFY(!w.isMatchRunning());
    }

    void anarchyBoard()
    {
        GameSetup s;
        s.anarchy = true;
        controller->newGame(s);
        board->setFreeMoves(controller->humanCanMoveFreely());
        drag("b1", "h7");  // a knight flying across the board
        QCOMPARE(lastSan(), QString("Nb1xh7"));
        board->setFreeMoves(controller->humanCanMoveFreely());
        click("e7");
        click("e5");  // a legal move still works by clicking
        QCOMPARE(lastSan(), QString("e5"));
        board->setFreeMoves(controller->humanCanMoveFreely());
        drag("a2", "a8");  // pawn to the last rank: a queen, no picker
        QCOMPARE(lastSan(), QString("a2xa8=Q"));
        board->flashMove(controller->game().moves().back().move);
        QApplication::processEvents();
        shot("anarchy_flash", board);
    }

    void anarchyWindow()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        w.resize(1280, 860);
        w.show();
        GameSetup s;
        s.anarchy = true;
        w.startGame(s, White);
        GameController *c = w.controller();
        for (const char *m : {"b1h7", "e7e5", "h7f8", "d8h4", "f2f3"})
            QVERIFY(c->playHumanMove(Move::fromUci(m)));
        // 1. Nb1xh7 e5 2. Nxf8 Qh4 3. f3: the f-pawn shielded the king from the queen,
        // so moving it is illegal and leaves the king hanging. The referee takes it.
        QVERIFY(c->game().termination() == Termination::KingCaptured);
        QTest::qWait(100);
        shot("anarchy_window", &w);
    }

    void engineManager()
    {
        QTemporaryDir tmp;
        const QString exe = writeOptionEngine(tmp);
        EngineManagerDialog dlg({});
        dlg.show();
        dlg.addEngine(exe);
        QTRY_VERIFY_WITH_TIMEOUT(!dlg.isProbing(), 5000);
        // The new engine is named after its "id name".
        auto *list = dlg.findChild<QListWidget *>();
        QCOMPARE(list->item(0)->text(), QString("Optioneer 2"));

        // One editor per option type, generated from the engine's list.
        QSpinBox *hash = dlg.findChild<QSpinBox *>();
        QVERIFY(hash);
        QCOMPARE(hash->maximum(), 1024);
        QCOMPARE(hash->value(), 16);
        hash->setValue(256);
        for (QCheckBox *c : dlg.findChildren<QCheckBox *>()) {
            if (c->text() == "Press when the engine starts")
                c->setChecked(true);
            else if (c->text().isEmpty())
                c->setChecked(true);  // Ponder
        }
        for (QComboBox *c : dlg.findChildren<QComboBox *>())
            c->setCurrentText("Risky");
        // "BookFile" gets a browse button; "Greeting" stays at its default.
        bool bookBrowse = false;
        for (QPushButton *b : dlg.findChildren<QPushButton *>())
            bookBrowse |= b->text() == "…";
        QVERIFY(bookBrowse);
        // Changed options are marked in the form.
        bool marked = false;
        for (QLabel *l : dlg.findChildren<QLabel *>())
            marked |= l->text() == "Hash" && l->styleSheet().contains("font-weight: 700");
        QVERIFY(marked);
        shot("enginemanager", &dlg);

        dlg.accept();
        const QList<EngineConfig> saved = dlg.engines();
        QCOMPARE(saved.size(), 1);
        const QMap<QString, QString> o = saved[0].options;
        QCOMPARE(o.value("Hash"), QString("256"));
        QCOMPARE(o.value("Ponder"), QString("true"));
        QCOMPARE(o.value("Style"), QString("Risky"));
        QVERIFY(o.contains("Clear Hash"));    // button: pressed at start
        QVERIFY(!o.contains("Greeting"));     // defaults are not stored
        QVERIFY(!o.contains("BookFile"));
        QCOMPARE(o.size(), 4);
    }

    void engineManagerResetAndErrors()
    {
        QTemporaryDir tmp;
        const QString exe = writeOptionEngine(tmp);
        EngineManagerDialog dlg({{"Opt", exe, {}, {}, {{"Hash", "512"}}},
                                 {"Broken", tmp.filePath("missing"), {}, {}, {{"Threads", "8"}}}});
        dlg.show();
        QTRY_VERIFY_WITH_TIMEOUT(!dlg.isProbing(), 5000);
        QSpinBox *hash = dlg.findChild<QSpinBox *>();
        QVERIFY(hash);
        QCOMPARE(hash->value(), 512);  // the saved value, not the default
        for (QPushButton *b : dlg.findChildren<QPushButton *>())
            if (b->text() == "Reset to defaults")
                b->click();
        QCOMPARE(hash->value(), 16);

        // An engine that cannot run keeps its saved options and shows why.
        dlg.selectEngine(1);
        bool shown = false;
        for (QLabel *l : dlg.findChildren<QLabel *>())
            shown |= l->text().startsWith("Not an executable file");
        QVERIFY(shown);
        dlg.accept();
        QVERIFY(dlg.engines()[0].options.isEmpty());  // reset to defaults: nothing stored
        QCOMPARE(dlg.engines()[1].options.value("Threads"), QString("8"));
    }

    void engineManagerRealEngines()
    {
        const QList<EngineConfig> engines = EngineStore::detectDefaults();
        int sf = -1;
        for (int i = 0; i < engines.size(); ++i)
            if (engines[i].name == "Stockfish")
                sf = i;
        if (sf < 0)
            QSKIP("Stockfish not installed");
        EngineManagerDialog dlg(engines);
        dlg.show();
        dlg.selectEngine(sf);
        QTRY_VERIFY_WITH_TIMEOUT(!dlg.isProbing(), 10000);
        QStringList labels;
        for (QLabel *l : dlg.findChildren<QLabel *>())
            labels << l->text();
        QVERIFY(labels.contains("Threads"));
        QVERIFY(labels.contains("Hash"));
        QVERIFY(labels.contains("Clear Hash"));
        shot("enginemanager_stockfish", &dlg);
        dlg.selectEngine(0);  // VerXhess: Threads 4 and Hash 512 show as changed
        QTRY_VERIFY_WITH_TIMEOUT(!dlg.isProbing(), 10000);
        shot("enginemanager_verxhess", &dlg);
        dlg.reject();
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

    void loadPgnAndAutoSave()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        QCOMPARE(w.autoSavePath(), tmp.filePath("games.pgn"));  // tests never touch the real collection
        GameController *c = w.controller();

        // Two finished games go to the auto-save file.
        for (const char *m : {"f2f3", "e7e5", "g2g4", "d8h4"})
            QVERIFY(c->playHumanMove(Move::fromUci(m)));
        GameSetup s;
        s.anarchy = true;
        w.startGame(s, White);
        for (const char *m : {"b1h7", "e7e5", "h7f8", "d8h4", "f2f3"})
            QVERIFY(c->playHumanMove(Move::fromUci(m)));
        QVERIFY(QFile::exists(w.autoSavePath()));

        // Several games: the picker comes up with the newest preselected.
        QString offered;
        QTimer::singleShot(0, this, [&] {
            auto *dlg = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            offered = dlg->textValue();
            dlg->accept();
        });
        QVERIFY(w.loadPgnFile(w.autoSavePath()));
        QVERIFY2(offered.startsWith("2.  Human – Human   0-1"), qPrintable(offered));
        QVERIFY(c->isLoadedGame());
        QVERIFY(!c->isRunning());
        QCOMPARE(c->game().plyCount(), 6);
        QVERIFY(!c->game().moves()[0].legal);
        QVERIFY(c->isRefereeMove(6));
        QVERIFY(c->game().termination() == Termination::KingCaptured);
        QCOMPARE(c->statusText(), QString("0-1  ·  Black wins by king captured"));
        QVERIFY(c->humanMoves().empty());  // a loaded game is for looking at
        QCOMPARE(w.windowTitle(), QString("Human vs Human — VerXgine"));
        w.resize(1280, 860);
        w.show();
        QTest::qWait(50);
        shot("loaded_game", &w);
        c->setViewPly(2);
        QCOMPARE(c->viewPly(), 2);

        // A loaded game is not auto-saved again, and Save PGN writes it back unchanged.
        QString error;
        QVERIFY(w.saveGameTo(tmp.filePath("again.pgn"), &error));
        std::vector<PgnGame> again;
        QFile f(tmp.filePath("again.pgn"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(readPgn(f.readAll().toStdString(), again));
        QCOMPARE(again.size(), size_t(1));
        QCOMPARE(again[0].game.position().fen(), c->game().position().fen());
    }

    void loadPgnEvalBar()
    {
        QTemporaryDir tmp;
        QFile f(tmp.filePath("one.pgn"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[White \"VerXhess\"]\n[Black \"Stockfish\"]\n[Result \"*\"]\n\n"
                "1. e4 {+0.30/18 1.00s} e5 {-2.50/20 1.10s} 2. Qh5 {+M3/30 0.5s} *\n");
        f.close();
        MainWindow w(tmp.filePath("engines.json"));
        QVERIFY(w.loadPgnFile(f.fileName()));
        GameController *c = w.controller();
        QCOMPARE(c->playerName(White), QString("VerXhess"));
        QCOMPARE(c->statusText(), QString("Loaded game  ·  VerXhess vs Stockfish  ·  no result"));
        // Comments are from White's view, SearchInfo from the mover's: Black's -2.50 is +250 for Black.
        QCOMPARE(c->moveInfo(1)->score, 30);
        QCOMPARE(c->moveInfo(2)->score, 250);
        QCOMPARE(c->moveInfo(2)->depth, 20);
        QVERIFY(c->moveInfo(3)->mate && c->moveInfo(3)->score == 3);
        QVERIFY(!w.loadPgnFile(tmp.filePath("missing.pgn")));
    }

    void pasteFenAndResign()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        GameController *c = w.controller();
        QVERIFY(!w.pasteFen("not a fen"));
        QVERIFY(w.pasteFen("  4k3/8/8/8/8/8/4P3/4K3 b - - 0 1\n"));
        QCOMPARE(QString::fromStdString(c->game().position().fen()), QString("4k3/8/8/8/8/8/4P3/4K3 b - - 0 1"));
        QVERIFY(!c->setup().anarchy);
        QVERIFY(c->playHumanMove(Move::fromUci("e8d7")));  // Black to move first
        // Not legal chess (two white kings): played in anarchy mode.
        QVERIFY(w.pasteFen("4k3/8/8/8/8/8/8/K3K3 w - - 0 1", false));
        QVERIFY(c->setup().anarchy);

        // Resign: in You vs You the side to move gives up.
        w.startGame(GameSetup(), White);
        QVERIFY(c->resigningSide() == White);
        QVERIFY(c->playHumanMove(Move::fromUci("e2e4")));
        QVERIFY(c->resigningSide() == Black);
        c->resign();
        QVERIFY(c->game().result() == Result::WhiteWins);
        QVERIFY(c->game().termination() == Termination::Resignation);
        QVERIFY(!c->resigningSide());
    }

    // Buttons in one row must line up: same height and top edge (and, for the
    // navigation row, exactly the same size).
    static void checkRow(const QList<QWidget *> &row, bool sameWidth, const char *what)
    {
        for (QWidget *w : row) {
            QVERIFY2(w, what);
            const QWidget *first = row.first();
            const QPoint top = w->mapTo(w->window(), QPoint(0, 0)), firstTop = first->mapTo(first->window(), QPoint(0, 0));
            QVERIFY2(w->height() == first->height() && top.y() == firstTop.y(),
                     qPrintable(QStringLiteral("%1: %2 is %3x%4 at y %5, %6 is %7x%8 at y %9")
                                    .arg(what, w->objectName()).arg(w->width()).arg(w->height()).arg(top.y())
                                    .arg(first->objectName()).arg(first->width()).arg(first->height()).arg(firstTop.y())));
            if (sameWidth)
                QVERIFY2(w->width() == first->width(), qPrintable(QString(what) + ": " + w->objectName()));
        }
    }

    void buttonAndClockSizesMatch()
    {
        QTemporaryDir tmp;
        QFile f(tmp.filePath("one.pgn"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[White \"Stockfish\"]\n[Black \"VerXhess\"]\n[Result \"*\"]\n\n1. e4 *\n");
        f.close();
        MainWindow w(tmp.filePath("engines.json"));
        w.resize(1280, 860);
        w.show();
        QVERIFY(w.loadPgnFile(f.fileName()));
        QTest::qWait(50);

        QList<QWidget *> nav;
        for (const char *n : {"navFirst", "navPrevious", "navNext", "navLast", "navFlip"})
            nav << w.findChild<QPushButton *>(n);
        checkRow(nav, true, "navigation");
        for (QWidget *b : nav)
            QCOMPARE(b->size(), QSize(76, 32));
        // The icons all have the same height too (they are painted, not font glyphs).
        for (QWidget *b : nav)
            QCOMPARE(static_cast<QPushButton *>(b)->icon().availableSizes().value(0),
                     static_cast<QPushButton *>(nav.first())->icon().availableSizes().value(0));

        auto *white = w.findChild<QLabel *>("whiteClock"), *black = w.findChild<QLabel *>("blackClock");
        QVERIFY(white && black);
        QVERIFY(white->text().contains("Stockfish") && black->text().contains("VerXhess"));
        QCOMPARE(white->size(), black->size());
        shot("nav_buttons", w.findChild<QPushButton *>("navFirst")->parentWidget());

        // Other button rows.
        QList<QWidget *> debugRow;
        for (QPushButton *b : w.findChildren<QPushButton *>())
            if (b->text() == "Clear")
                debugRow << b;
        QCOMPARE(debugRow.size(), 1);

        EngineManagerDialog mgr({});
        mgr.show();
        QTest::qWait(20);
        QList<QWidget *> mgrRow;
        for (QPushButton *b : mgr.findChildren<QPushButton *>())
            if (b->text() == "Add…" || b->text() == "Remove")
                mgrRow << b;
        QCOMPARE(mgrRow.size(), 2);
        checkRow(mgrRow, false, "engine manager list buttons");
        QList<QWidget *> mgrBox;
        for (QDialogButtonBox *bb : mgr.findChildren<QDialogButtonBox *>())
            for (QAbstractButton *b : bb->buttons())
                mgrBox << b;
        checkRow(mgrBox, false, "engine manager OK/Cancel");

        NewGameDialog dlg({});
        dlg.show();
        QTest::qWait(20);
        QList<QWidget *> dlgRow;
        for (QAbstractButton *b : dlg.findChild<QDialogButtonBox *>()->buttons())
            dlgRow << b;
        QCOMPARE(dlgRow.size(), 2);
        checkRow(dlgRow, false, "new game Start/Cancel");
    }

    void searchTreePanel()
    {
        std::optional<EngineConfig> vx;
        for (const EngineConfig &e : EngineStore::detectDefaults())
            if (e.name == "VerXhess")
                vx = e;
        if (!vx)
            QSKIP("VerXhess not installed");
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        w.resize(1500, 900);
        w.show();
        QVERIFY(w.searchTreeDock()->isHidden());
        QVERIFY(!w.controller()->searchTree());
        w.searchTreeDock()->show();  // View -> Search tree
        QVERIFY(w.controller()->searchTree());

        GameSetup s;
        s.start.setFen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
        s.engines[White] = vx;
        s.timeControl = TimeControl::moveTime(1500);
        w.startGame(s, White);
        SearchTreeWidget *tree = w.searchTreeWidget();
        QTRY_VERIFY_WITH_TIMEOUT(tree->hasTree() && tree->tree().depth >= 8, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(w.controller()->game().plyCount(), 1, 10000);
        QTest::qWait(600);  // let the circles settle

        // The main line is real SAN from the board position.
        const QStringList line = tree->mainLine();
        QVERIFY2(line.size() >= 3, qPrintable(line.join(' ')));
        Position root;
        root.setFen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
        QVERIFY2(parseSan(root, line.first().toStdString()).isNull() == false, qPrintable(line.first()));

        // Hovering a circle picks it (and shows the tooltip).
        const QPointF at = tree->nodeCenter(1);
        QMouseEvent move(QEvent::MouseMove, at, tree->mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(tree, &move);
        QCOMPARE(tree->hoveredNode(), 1);
        shot("search_tree", &w);
        shot("search_tree_panel", tree);

        // Closing the panel turns the option off again.
        w.searchTreeDock()->hide();
        QVERIFY(!w.controller()->searchTree());
        w.controller()->stopGame();
    }

    void soundsAreQuietWoodenKnocks()
    {
        for (sound::Sound snd : sound::AllSounds) {
            const std::vector<int16_t> x = sound::synthesize(snd);
            const QString name = sound::name(snd);
            QVERIFY2(!x.empty() && x.size() < size_t(sound::SampleRate), qPrintable(name));  // under a second
            int peak = 0;
            for (int16_t v : x)
                peak = std::max(peak, std::abs(int(v)));
            // Quiet: peaks between about -20 and -6 dBFS.
            QVERIFY2(peak > 3000 && peak < 16500, qPrintable(name + ": peak " + QString::number(peak)));
            // A knock, not a beep: loud only briefly (time above -20 dB of the peak, 5 ms windows).
            const int win = sound::SampleRate / 200;
            int loudWindows = 0;
            for (size_t i = 0; i + win <= x.size(); i += win) {
                double sum = 0;
                for (int k = 0; k < win; ++k)
                    sum += std::abs(int(x[i + k]));
                loudWindows += sum / win > peak * 0.1;
            }
            QVERIFY2(loudWindows * 5 < 300, qPrintable(name + QStringLiteral(": loud for %1 ms").arg(loudWindows * 5)));
            const QByteArray wav = sound::wavFile(x);
            QVERIFY(wav.startsWith("RIFF") && wav.mid(8, 4) == "WAVE");
            QCOMPARE(wav.size(), qsizetype(44 + 2 * x.size()));
        }
        // The same sounds on every run.
        QVERIFY(sound::synthesize(sound::Sound::Capture) == sound::synthesize(sound::Sound::Capture));
    }

    void soundForEachKindOfMove()
    {
        using sound::Sound;
        auto after = [](const char *fen, const char *uci) {
            Game g;
            Position p;
            p.setFen(fen);
            g.reset(p);
            const Move m = Move::fromUci(uci);
            if (!g.play(m)) {  // anarchy move
                Position next = g.position();
                next.makeAnarchyMove(m);
                g.playForced(m, anarchySan(g.position(), m), false, next);
            }
            return SoundPlayer::soundFor(g, 1);
        };
        QVERIFY(after(Position::StartFen, "e2e4") == Sound::Move);
        QVERIFY(after("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5") == Sound::Capture);
        QVERIFY(after("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6") == Sound::Capture);  // en passant
        QVERIFY(after("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1g1") == Sound::Castle);
        QVERIFY(after("8/P3k3/8/8/8/8/8/4K3 w - - 0 1", "a7a8q") == Sound::Promote);
        QVERIFY(after("4k3/8/8/8/8/8/8/R3K3 w - - 0 1", "a1a8") == Sound::Check);
        QVERIFY(after(Position::StartFen, "b1h7") == Sound::Capture);  // anarchy knight takes h7
    }

    void soundsInTheWindow()
    {
        using sound::Sound;
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        SoundPlayer *sp = w.soundPlayer();
        GameController *c = w.controller();
        QVERIFY(sp->isEnabled());
        QVERIFY(c->playHumanMove(Move::fromUci("f2f3")));
        QVERIFY(sp->lastPlayed() == Sound::Move);
        QVERIFY(c->playHumanMove(Move::fromUci("e7e5")));
        QVERIFY(c->playHumanMove(Move::fromUci("g2g4")));
        const int before = sp->playCount();
        QVERIFY(c->playHumanMove(Move::fromUci("d8h4")));  // mate: one game-end sound, no check sound
        QCOMPARE(sp->playCount(), before + 1);
        QVERIFY(sp->lastPlayed() == Sound::GameWin);  // You vs You: someone won

        // Browsing forward plays the move's sound; jumping does not.
        c->setViewPly(3);
        w.stepForward();
        QCOMPARE(c->viewPly(), 4);
        QVERIFY(sp->lastPlayed() == Sound::Check);
        const int count = sp->playCount();
        w.stepForward();  // already at the end
        QCOMPARE(sp->playCount(), count);

        // Muted: nothing plays. Stopping a game makes no game-end sound.
        sp->setEnabled(false);
        w.startGame(GameSetup(), White);
        QVERIFY(c->playHumanMove(Move::fromUci("e2e4")));
        QCOMPARE(sp->playCount(), count);
        sp->setEnabled(true);
        c->stopGame();
        QCOMPARE(sp->playCount(), count);

        // Loading a game is silent.
        QFile f(tmp.filePath("g.pgn"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("1. e4 e5 2. Nf3 Nc6 *\n");
        f.close();
        QVERIFY(w.loadPgnFile(f.fileName()));
        QCOMPARE(sp->playCount(), count);

        // Low time: one tick-tock when a human's clock goes under 10 s.
        GameSetup s;
        s.timeControl = TimeControl::clock(10300, 0);
        w.startGame(s, White);
        QTRY_VERIFY_WITH_TIMEOUT(sp->lastPlayed() == Sound::LowTime, 2000);
        const int ticks = sp->playCount();
        QTest::qWait(300);
        QCOMPARE(sp->playCount(), ticks);  // only once
        c->stopGame();

        // The volume setting is kept.
        sp->setVolume(35);
        SoundPlayer other(true);
        QCOMPARE(other.volume(), 35);
        QVERIFY(w.findChild<QSlider *>("volume"));
        // Screenshot of View -> Sound, opened.
        w.resize(1280, 860);
        w.show();
        for (QMenu *m : w.findChildren<QMenu *>())
            if (m->title() == "S&ound" || m->title() == "&Pieces" || m->title() == "&Board") {
                m->popup(QPoint(0, 0));
                QTest::qWait(100);
                shot(m->title().remove('&').toLower() + "_menu", m);
                m->close();
            }
    }

    void bundledPyChessSounds()
    {
        using sound::Sound;
        SoundPlayer sp(true);
        // Every sound is a PyChess recording now; promotion and low time reuse the move click.
        for (Sound s : sound::AllSounds) {
            QVERIFY2(sp.isBundled(s), sound::name(s));
            QCOMPARE(sp.origin(s), QString("PyChess (GPL-3.0-or-later)"));
        }
        QCOMPARE(sp.fileFor(Sound::Promote), QString(":/resources/sounds/move.wav"));
        QCOMPARE(sp.fileFor(Sound::LowTime), QString(":/resources/sounds/move.wav"));
        QCOMPARE(sp.fileFor(Sound::GameLoss), QString(":/resources/sounds/game-loss.wav"));
        QCOMPARE(sp.fileFor(Sound::Move), QString(":/resources/sounds/move.wav"));
        QCOMPARE(sp.origin(Sound::Capture), QString("PyChess (GPL-3.0-or-later)"));
        // Exactly the files named in resources/sounds/LICENSE.md.
        auto sha = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256).toHex()
                                               : QByteArray();
        };
        QCOMPARE(sha(":/resources/sounds/move.wav"), QByteArray("6cced7464f9f1d6882df733971957c8f0a3d9b0fba01ee74b4ba9bc3e8d35272"));
        QCOMPARE(sha(":/resources/sounds/capture.wav"), QByteArray("350c3b66eb03f5d8039e3944a7a945a5ac9c8a37d58df71cfb6c7cbddc8fcaa4"));
        const std::pair<const char *, const char *> more[] = {
            {"check", "ee38593c1fb2090f66bd80936fb01be2a97659a0b27d58ed2538cfb9c0e4b4c5"},
            {"castle", "af72c88f87141a4a82e876bfb9c3a60628b8f528c7f85bd3638bf948e0964bcc"},
            {"game-win", "2bcbc9cd9573eb985294c27fb1faa3c28b9b509365458dc8aa8cc6b6812394af"},
            {"game-loss", "e3e9c1bf6e80e1c6517d230cdad29563dcf50453bac0736a259e0686a1253878"},
            {"game-draw", "7be1c72a64cfc1ff26d96a08044d69291f6797ad1ea649c700038901c9db5062"},
        };
        for (const auto &[name, hash] : more)
            QCOMPARE(sha(QStringLiteral(":/resources/sounds/%1.wav").arg(name)), QByteArray(hash));
        // Game end from your side: You vs Engine has a side, other modes do not.
        QVERIFY(SoundPlayer::endSoundFor(Result::BlackWins, White) == Sound::GameLoss);
        QVERIFY(SoundPlayer::endSoundFor(Result::BlackWins, Black) == Sound::GameWin);
        QVERIFY(SoundPlayer::endSoundFor(Result::Draw, White) == Sound::GameDraw);
        QVERIFY(SoundPlayer::endSoundFor(Result::WhiteWins, std::nullopt) == Sound::GameWin);
        // The export copies them as they are.
        QTemporaryDir tmp;
        QVERIFY(SoundPlayer::exportBuiltIn(tmp.path()));
        QCOMPARE(sha(tmp.filePath("move.wav")), sha(":/resources/sounds/move.wav"));
        QVERIFY(QFileInfo(tmp.filePath("move.wav")).isWritable());
        // Qt can load them from the resources (qrc: URL), as the real player does.
        QSoundEffect e;
        e.setSource(QUrl("qrc:/resources/sounds/capture.wav"));
        QTRY_VERIFY_WITH_TIMEOUT(e.status() != QSoundEffect::Loading && e.status() != QSoundEffect::Null, 3000);
        QCOMPARE(e.status(), QSoundEffect::Ready);
    }

    void ownSoundFiles()
    {
        using sound::Sound;
        // The test's own temporary config folder (see main), never the real one.
        QVERIFY(SoundPlayer::userDirectory().startsWith(qEnvironmentVariable("XDG_CONFIG_HOME")));
        SoundPlayer sp(true);
        QVERIFY(!sp.isCustom(Sound::Capture));
        QVERIFY(QFile::exists(sp.fileFor(Sound::Capture)));  // generated into the cache

        QString error;
        QVERIFY(SoundPlayer::exportBuiltIn(SoundPlayer::userDirectory() + "/built-in", &error));
        QCOMPARE(QDir(SoundPlayer::userDirectory() + "/built-in").entryList({"*.wav"}).size(), 9);
        sp.reload();
        QVERIFY(!sp.isCustom(Sound::Capture));  // the subfolder is only a copy to start from

        const QString own = SoundPlayer::userDirectory() + "/capture.ogg";
        QVERIFY(QFile::copy(SoundPlayer::userDirectory() + "/built-in/move.wav", own));
        sp.reload();
        QVERIFY(sp.isCustom(Sound::Capture));
        QCOMPARE(sp.fileFor(Sound::Capture), own);
        QVERIFY(!sp.isCustom(Sound::Move));
        QFile::remove(own);
        sp.reload();
        QVERIFY(!sp.isCustom(Sound::Capture));
    }

    void pieceSetsRender()
    {
        // Every built-in set: all 12 pieces load and draw a solid, visible figure.
        const QList<PieceSet> sets = PieceSet::builtIn();
        QCOMPARE(sets.size(), 6);
        // A sheet with one row per set, on alternating light and dark squares.
        QImage sheet(12 * 64, 6 * 64, QImage::Format_ARGB32);
        QPainter sp(&sheet);
        for (int y = 0; y < 6; ++y)
            for (int x = 0; x < 12; ++x)
                sp.fillRect(x * 64, y * 64, 64, 64, QColor((x + y) % 2 ? "#8e8e8e" : "#dcdcdc"));
        for (int si = 0; si < sets.size(); ++si) {
            const PieceSet &set = sets[si];
            int col = 0;
            for (Color c : {White, Black})
                for (PieceType t : {King, Queen, Rook, Bishop, Knight, Pawn}) {
                    const Piece p = makePiece(c, t);
                    QVERIFY2(QFile::exists(set.file(p)), qPrintable(set.file(p)));
                    QSvgRenderer r(set.file(p));
                    QVERIFY2(r.isValid(), qPrintable(set.file(p)));
                    QImage img(96, 96, QImage::Format_ARGB32);
                    img.fill(Qt::transparent);
                    {
                        QPainter ip(&img);
                        r.setAspectRatioMode(Qt::KeepAspectRatio);
                        r.render(&ip);
                    }
                    int opaque = 0;
                    for (int y = 0; y < 96; ++y)
                        for (int x = 0; x < 96; ++x)
                            opaque += qAlpha(img.pixel(x, y)) > 128;
                    // A piece covers a good part of its square (pawns least, about 10%).
                    QVERIFY2(opaque > 96 * 96 / 20, qPrintable(QStringLiteral("%1: %2 opaque pixels").arg(set.file(p)).arg(opaque)));
                    sp.drawImage(QRect(col * 64 + 4, si * 64 + 4, 56, 56), img);
                    ++col;
                }
        }
        sp.end();
        if (const QString dir = qEnvironmentVariable("VERXGINE_SHOT_DIR"); !dir.isEmpty())
            sheet.save(dir + "/piece_sheet.png");

        // Each set and each board theme on a real board, for looking at.
        BoardWidget b;
        b.resize(320, 320);
        Position pos;
        pos.setFen("r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/3P1N2/PPP2PPP/RNBQK2R w KQkq - 1 5");
        b.setPosition(pos);
        for (const PieceSet &set : sets) {
            b.setPieceSet(set);
            QCOMPARE(b.pieceSet().id, set.id);
            shot("set_" + set.id, &b);
        }
        b.setPieceSet(PieceSet::byId("cburnett"));
        for (const BoardTheme &t : BoardTheme::all()) {
            b.setBoardTheme(t);
            shot("theme_" + t.id, &b);
        }
    }

    void boardThemesAreBrightAndClear()
    {
        // For eyes that mix up dark colors: light squares really light, a clear step
        // to the dark ones, and no blue or violet hue in either.
        for (const BoardTheme &t : BoardTheme::all()) {
            auto luminance = [](const QColor &c) { return 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF(); };
            QVERIFY2(luminance(t.light) > 0.75, qPrintable(t.id));
            QVERIFY2(luminance(t.dark) > 0.2, qPrintable(t.id + " dark squares too dark"));
            QVERIFY2(luminance(t.light) - luminance(t.dark) > 0.25, qPrintable(t.id + " squares too alike"));
            for (const QColor &c : {t.light, t.dark})
                QVERIFY2(c.hsvSaturation() < 40 || c.hsvHue() < 180 || c.hsvHue() > 320,
                         qPrintable(t.id + ": blue or violet " + c.name()));
        }
    }

    void ownPieceSets()
    {
        QVERIFY(PieceSet::userDirectory().startsWith(qEnvironmentVariable("XDG_CONFIG_HOME")));
        QTemporaryDir src;
        // PNG pieces with long names in mixed case, plus files that are not pieces.
        const char *types[] = {"King", "Queen", "Rook", "Bishop", "Knight", "Pawn"};
        for (const char *color : {"White", "Black"})
            for (const char *type : types) {
                QImage img(60, 80, QImage::Format_ARGB32);  // not square: must keep its proportions
                img.fill(QColor(color == QString("White") ? "#fafafa" : "#101010"));
                QVERIFY(img.save(src.filePath(QStringLiteral("%1_%2.png").arg(color, type))));
            }
        QFile readme(src.filePath("readme.txt"));
        QVERIFY(readme.open(QIODevice::WriteOnly));
        readme.close();

        // One piece missing: refused, and the message says which.
        QFile::rename(src.filePath("Black_Knight.png"), src.filePath("knight-spare.png"));
        QStringList missing;
        QVERIFY(!PieceSet::fromFolder(src.path(), &missing));
        QCOMPARE(missing, QStringList{"bn (blackknight)"});
        QFile::rename(src.filePath("knight-spare.png"), src.filePath("black-knight.png"));

        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        // Dropping the folder on the window adds it and switches to it.
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(src.path())});
        QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&w, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent drop(QPointF(10, 10), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&w, &drop);
        const QString id = w.board()->pieceSet().id;
        QVERIFY2(id.startsWith("own:"), qPrintable(id));
        QVERIFY(w.board()->pieceSet().own);
        QVERIFY(w.board()->pieceSet().file(makePiece(Black, Knight)).startsWith(PieceSet::userDirectory()));
        QCOMPARE(QDir(PieceSet::userDirectory() + '/' + id.mid(4)).entryList(QDir::Files).size(), 12);  // only the pieces
        delete mime;

        // Remembered, and listed in View -> Pieces under "Own sets".
        QCOMPARE(QSettings().value("look/pieces").toString(), id);
        MainWindow again(tmp.filePath("engines.json"));
        QCOMPARE(again.board()->pieceSet().id, id);
        QMenu *pieces = nullptr;
        for (QMenu *m : again.findChildren<QMenu *>())
            if (m->title() == "&Pieces")
                pieces = m;
        QVERIFY(pieces);
        emit pieces->aboutToShow();
        QStringList names;
        for (QAction *a : pieces->actions())
            if (a->isCheckable())
                names << a->text() + (a->isChecked() ? "*" : "");
        QCOMPARE(names.size(), 7);
        QVERIFY2(names.last() == QDir(src.path()).dirName() + "*", qPrintable(names.join(", ")));

        // The same folder again gets its own name; board themes are remembered too.
        QVERIFY(again.addPieceSet(src.path()));
        QVERIFY(again.board()->pieceSet().id.endsWith("-2"));
        again.chooseBoardTheme("green");
        QCOMPARE(MainWindow(tmp.filePath("engines.json")).board()->boardTheme().id, QString("green"));
        again.chooseBoardTheme("grey");
        again.choosePieceSet("cburnett");

        // A non-square PNG piece is drawn centered, not stretched.
        BoardWidget b;
        b.resize(400, 400);
        b.setPieceSet(*PieceSet::fromFolder(src.path()));
        Position p;
        p.setFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
        b.setPosition(p);
        const QImage img = b.grab().toImage();
        const int sq = 400 / 8;  // e1: file e, bottom rank
        QCOMPARE(img.pixelColor(4 * sq + sq / 2, 7 * sq + sq / 2), QColor("#fafafa"));
        QVERIFY(img.pixelColor(4 * sq + 3, 7 * sq + sq / 2) != QColor("#fafafa"));  // left edge: square shows
    }

    void animationSlides()
    {
        const Position start;
        const Move e4 = Move::fromUci("e2e4");
        board->setPosition(start.after(e4));
        board->animateMove(start, e4, false);
        QVERIFY(board->isAnimating() && !board->isTeleporting());
        // Early on the pawn is about halfway (ease-out), and not yet on e4.
        QImage img = frame(0.2);
        QVERIFY2(countIn(img, "e3", isWhite) > 150, "pawn between e2 and e4");
        QCOMPARE(countIn(img, "e4", isWhite), 0);
        QVERIFY(countIn(frame(1.0), "e4", isWhite) > 150);
        // Left alone it ends by itself, in about SlideMs.
        board->animateMove(start, e4, false);
        QTRY_VERIFY_WITH_TIMEOUT(!board->isAnimating(), 1000);
        QVERIFY(countIn(board->grab().toImage(), "e4", isWhite) > 150);

        // Castling: the rook slides too.
        Position castle;
        castle.setFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
        const Move oo = Move::fromUci("e1g1");
        board->setPosition(castle.after(oo));
        board->animateMove(castle, oo, false);
        img = frame(0.0);
        QVERIFY(countIn(img, "h1", isWhite) > 150 && countIn(img, "e1", isWhite) > 150);
        QCOMPARE(countIn(img, "f1", isWhite), 0);
        img = frame(1.0);
        QVERIFY(countIn(img, "f1", isWhite) > 150 && countIn(img, "g1", isWhite) > 150);

        // En passant: the pawn taken beside the target fades out.
        Position ep;
        ep.setFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
        const Move exd6 = Move::fromUci("e5d6");
        board->setPosition(ep.after(exd6));
        board->animateMove(ep, exd6, false);
        QVERIFY(countIn(frame(0.0), "d5", isBlack) > 100);
        QCOMPARE(countIn(frame(1.0), "d5", isBlack), 0);

        // Backwards (browsing): from e4 back to e2.
        board->setPosition(start);
        board->animateMove(start, e4, false, true);
        img = frame(0.0);
        QVERIFY(countIn(img, "e4", isWhite) > 150);
        QCOMPARE(countIn(img, "e2", isWhite), 0);
        QVERIFY(countIn(frame(1.0), "e2", isWhite) > 150);

        // Switched off: nothing moves.
        board->setPosition(start.after(e4));
        board->setAnimationsEnabled(false);
        board->animateMove(start, e4, false);
        QVERIFY(!board->isAnimating());
        board->setAnimationsEnabled(true);
    }

    void animationTeleport()
    {
        // Anarchy: the knight from b1 to h7, straight along the b1-h7 diagonal.
        const Position start;
        const Move m = Move::fromUci("b1h7");
        Position after = start;
        after.makeAnarchyMove(m);
        board->setPosition(after);
        board->animateMove(start, m, true);
        QVERIFY(board->isTeleporting());
        // In flight: a bright beam across the board, ghost knights behind the real one.
        QImage img = frame(0.2);
        shot("teleport_flight", board);
        for (const char *sq : {"c2", "d3", "e4", "f5"})
            QVERIFY2(countIn(img, sq, isYellowish) > 40, sq);
        // Landed: a ring bursts around h7 and spills into g7 and h6.
        img = frame(0.55);
        shot("teleport_ring", board);
        QVERIFY(countIn(img, "g7", isYellowish) + countIn(img, "h6", isYellowish) > 20);
        QVERIFY(countIn(img, "h7", isWhite) > 100);  // the knight is there
        // Over: nothing yellow left on the board.
        img = frame(1.0);
        int yellow = 0;
        for (const char *sq : {"c2", "d3", "e4", "f5", "g6", "g7", "h6"})
            yellow += countIn(img, sq, isYellowish);
        QCOMPARE(yellow, 0);
        board->setPosition(start);
        board->animateMove(after, m, true);  // and it ends by itself
        board->setPosition(after);
        board->animateMove(start, m, true);
        QTRY_VERIFY_WITH_TIMEOUT(!board->isAnimating(), 2000);
    }

    void animationNotForDraggedMoves()
    {
        drag("e2", "e4");  // the piece is already where it was dropped
        QCOMPARE(lastSan(), QString("e4"));
        board->animateMove(Position(), Move::fromUci("e2e4"), false);
        QVERIFY(!board->isAnimating());
        const Position before = controller->game().position();
        click("d7");
        click("d5");  // clicked: it slides
        QCOMPARE(lastSan(), QString("d5"));
        board->animateMove(before, Move::fromUci("d7d5"), false);
        QVERIFY(board->isAnimating());
    }

    void animationInTheWindow()
    {
        QTemporaryDir tmp;
        MainWindow w(tmp.filePath("engines.json"));
        BoardWidget *b = w.board();
        GameController *c = w.controller();
        QVERIFY(c->playHumanMove(Move::fromUci("e2e4")));
        QVERIFY(b->isAnimating());
        QTRY_VERIFY_WITH_TIMEOUT(!b->isAnimating(), 1000);
        QVERIFY(c->playHumanMove(Move::fromUci("e7e5")));
        QVERIFY(c->playHumanMove(Move::fromUci("g1f3")));
        QTRY_VERIFY_WITH_TIMEOUT(!b->isAnimating(), 1000);
        c->setViewPly(2);  // one back: slides back
        QVERIFY(b->isAnimating());
        c->setViewPly(3);  // one forward
        QVERIFY(b->isAnimating());
        c->setViewPly(0);  // a jump: no slide
        QVERIFY(!b->isAnimating());
        c->setViewPly(3);
        QVERIFY(!b->isAnimating());

        // A new game, a loaded game, a pasted position: shown at once.
        w.startGame(GameSetup(), White);
        QVERIFY(!b->isAnimating());
        QFile f(tmp.filePath("g.pgn"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("1. e4 e5 2. Nf3 *\n");
        f.close();
        c->setViewPly(0);
        QVERIFY(w.loadPgnFile(f.fileName()));
        QVERIFY(!b->isAnimating());

        // Anarchy: an illegal move teleports, a legal one slides.
        GameSetup s;
        s.anarchy = true;
        w.startGame(s, White);
        QVERIFY(c->playHumanMove(Move::fromUci("b1h7")));
        QVERIFY(b->isTeleporting());
        QVERIFY(c->playHumanMove(Move::fromUci("e7e5")));
        QVERIFY(b->isAnimating() && !b->isTeleporting());

        // The mate that ends a game still slides in fully (the game-over refresh keeps it).
        w.startGame(GameSetup(), White);
        for (const char *m : {"f2f3", "e7e5", "g2g4"})
            QVERIFY(c->playHumanMove(Move::fromUci(m)));
        QVERIFY(c->playHumanMove(Move::fromUci("d8h4")));
        QVERIFY(c->game().isOver());
        QVERIFY(b->isAnimating());

        // View -> Animate moves is remembered.
        QAction *toggle = nullptr;
        for (QAction *a : w.findChildren<QAction *>())
            if (a->text() == "&Animate moves")
                toggle = a;
        QVERIFY(toggle && toggle->isChecked());
        toggle->setChecked(false);
        QVERIFY(!b->animationsEnabled());
        QCOMPARE(MainWindow(tmp.filePath("engines.json")).board()->animationsEnabled(), false);
        toggle->setChecked(true);
    }

    void arrowsAndSquareMarks()
    {
        using MC = BoardWidget::MarkColor;
        rightDrag("e2", "e4");
        QCOMPARE(int(board->arrows().size()), 1);
        QVERIFY(board->arrows()[0].from == parseSquare("e2") && board->arrows()[0].to == parseSquare("e4"));
        QVERIFY(board->arrows()[0].color == MC::Green);
        // Drawn: green pixels on the shaft over e3.
        auto isGreen = [](const QColor &c) { return c.green() > 180 && c.red() < 150 && c.blue() < 170; };
        QVERIFY(countIn(board->grab().toImage(), "e3", +isGreen) > 100);
        // The same arrow again removes it; with Shift it is red instead.
        rightDrag("e2", "e4");
        QVERIFY(board->arrows().empty());
        rightDrag("g1", "f3", Qt::ShiftModifier);
        rightDrag("g1", "f3", Qt::ControlModifier);  // another color replaces it
        QCOMPARE(int(board->arrows().size()), 1);
        QVERIFY(board->arrows()[0].color == MC::Yellow);
        rightDrag("d1", "h5", Qt::AltModifier);
        QVERIFY(board->arrows()[1].color == MC::Cyan);
        // A right click marks a square; again removes the mark.
        rightDrag("d4", "d4", Qt::ShiftModifier);
        QCOMPARE(int(board->squareMarks().size()), 1);
        QVERIFY(board->squareMarks()[0].color == MC::Red);
        rightDrag("e5", "e5");
        rightDrag("e5", "e5");
        QCOMPARE(int(board->squareMarks().size()), 1);
        shot("arrows", board);
        // No move is made by any of this.
        QCOMPARE(controller->game().plyCount(), 0);
        // A left click clears everything.
        click("a5");
        QVERIFY(board->arrows().empty() && board->squareMarks().empty());
        // So does the next position; refreshing the same one keeps them.
        rightDrag("e2", "e4");
        board->setPosition(controller->game().position());
        QCOMPARE(int(board->arrows().size()), 1);
        QVERIFY(controller->playHumanMove(Move::fromUci("d2d4")));
        QVERIFY(board->arrows().empty());
        // The right button does not disturb a selected piece's move either.
        click("e7");
        rightDrag("a7", "a5");
        click("e7");
        click("e5");
        QCOMPARE(lastSan(), QString("e5"));
    }

    void newGameFromShownPosition()
    {
        Position p;
        p.setFen("4k3/8/8/8/8/8/8/K3K3 w - - 0 1");
        NewGameDialog dlg({});
        dlg.offerPosition(p, true);
        dlg.findChild<QRadioButton *>()->setChecked(true);  // You vs You
        auto *anarchy = dlg.findChild<QCheckBox *>();
        anarchy->setChecked(false);
        auto hint = [&] {
            for (QLabel *l : dlg.findChildren<QLabel *>())
                if (l->text().startsWith("This position is not legal"))
                    return true;
            return false;
        };
        QVERIFY(hint());
        dlg.show();
        QApplication::processEvents();
        shot("newgame_position", &dlg);
        anarchy->setChecked(true);
        QVERIFY(!hint());
        QCOMPARE(dlg.setup().start.fen(), p.fen());
    }
};

int main(int argc, char **argv)
{
    // Settings, sound folder, cache and saved games all go to a throwaway folder:
    // a test that mutes the sound must not mute the real VerXgine.
    QTemporaryDir home;
    for (const char *var : {"XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME"})
        qputenv(var, (home.path() + '/' + var).toUtf8());
    QApplication app(argc, argv);
    QApplication::setOrganizationName("verxgine");
    QApplication::setApplicationName("VerXgine");
    theme::apply(app);
    GuiTest t;
    return QTest::qExec(&t, argc, argv);
}

#include "gui_test.moc"
