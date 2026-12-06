// Engine tests: UCI parsing, time controls, the engine store, and real games
// against VerXhess / Stockfish (skipped if not installed) and fake engines
// (small shell scripts written by the test) that misbehave on purpose.
#include "game/gamecontroller.h"
#include "chess/pgn.h"
#include "game/timecontrol.h"
#include "uci/engineconfig.h"
#include "game/analyzer.h"
#include "game/match.h"
#include "uci/searchtree.h"
#include "uci/uciengine.h"
#include "ui/evalbar.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace chess;

class EngineTest : public QObject {
    Q_OBJECT

    QTemporaryDir tmp;

    // A fake UCI engine: answers the handshake, then runs `onGo` (shell code) for every "go".
    EngineConfig fakeEngine(const QString &name, const QString &onGo)
    {
        QString path = tmp.filePath(name + ".sh");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            qFatal("cannot write %s", qPrintable(path));
        f.write(QStringLiteral(
                    "#!/bin/bash\n"
                    "while read -r cmd rest; do\n"
                    "  case \"$cmd\" in\n"
                    "    uci) echo 'id name %1'; echo 'option name Style type combo default Solid var Solid var Wild';\n"
                    "         echo 'option name Clear Hash type button'; echo uciok ;;\n"
                    "    isready) echo readyok ;;\n"
                    "    go) %2 ;;\n"
                    "    quit) exit 0 ;;\n"
                    "  esac\n"
                    "done\n")
                    .arg(name, onGo)
                    .toUtf8());
        f.close();
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        return EngineConfig{name, path, {}, {}, {}};
    }

    static std::optional<EngineConfig> installed(const QString &name)
    {
        for (const EngineConfig &e : EngineStore::detectDefaults())
            if (e.name == name)
                return e;
        return std::nullopt;
    }

    static GameSetup humanVs(const EngineConfig &engine, Color human, TimeControl tc)
    {
        GameSetup s;
        s.engines[opposite(human)] = engine;
        s.timeControl = tc;
        return s;
    }

private slots:
    void optionParsing()
    {
        UciOption o;
        QVERIFY(UciOption::parse("option name Hash type spin default 16 min 1 max 33554432", o));
        QCOMPARE(o.name, QString("Hash"));
        QVERIFY(o.type == UciOption::Type::Spin);
        QCOMPARE(o.defaultValue, QString("16"));
        QCOMPARE(o.min, 1);
        QVERIFY(UciOption::parse("option name Clear Hash type button", o));
        QCOMPARE(o.name, QString("Clear Hash"));
        QVERIFY(o.type == UciOption::Type::Button);
        QVERIFY(UciOption::parse("option name Style type combo default Normal var Solid var Normal var Risky Play", o));
        QVERIFY(o.type == UciOption::Type::Combo);
        QCOMPARE(o.vars, (QStringList{"Solid", "Normal", "Risky Play"}));
        QVERIFY(UciOption::parse("option name SyzygyPath type string default <empty>", o));
        QVERIFY(o.type == UciOption::Type::String);
        QVERIFY(o.defaultValue.isEmpty());
        QVERIFY(UciOption::parse("option name Ponder type check default false", o));
        QVERIFY(o.type == UciOption::Type::Check);
        QVERIFY(!UciOption::parse("option type spin", o));
    }

    void infoParsing()
    {
        SearchInfo i = SearchInfo::parse(
            "info depth 12 seldepth 18 multipv 1 score cp -35 upperbound nodes 123456 nps 999 hashfull 12 "
            "tbhits 0 time 250 pv e2e4 e7e5 g1f3");
        QCOMPARE(i.depth, 12);
        QCOMPARE(i.seldepth, 18);
        QVERIFY(i.hasScore && !i.mate);
        QCOMPARE(i.score, -35);
        QVERIFY(i.upperbound);
        QCOMPARE(i.nodes, 123456);
        QCOMPARE(i.timeMs, 250);
        QCOMPARE(i.pv, (QStringList{"e2e4", "e7e5", "g1f3"}));
        i = SearchInfo::parse("info depth 30 score mate -3 wdl 0 0 1000 pv h7h8");
        QVERIFY(i.mate);
        QCOMPARE(i.score, -3);
        QCOMPARE(i.pv, QStringList{"h7h8"});
        i = SearchInfo::parse("info string NNUE evaluation using nn-1a298aa575a0.nnue");
        QCOMPARE(i.string, QString("NNUE evaluation using nn-1a298aa575a0.nnue"));
    }

    void timeControls()
    {
        TimeControl tc;
        QVERIFY(TimeControl::parse("5+0.05", tc));
        QVERIFY(tc.type == TimeControl::Type::Clock);
        QCOMPARE(tc.baseMs, 300000);
        QCOMPARE(tc.incrementMs, 50);
        QCOMPARE(tc.toString(), QString("5+0.05"));
        QVERIFY(TimeControl::parse("3 + 2", tc));
        QCOMPARE(tc.toString(), QString("3+2"));
        QVERIFY(TimeControl::parse("0.5s/move", tc));
        QCOMPARE(tc.moveTimeMs, 500);
        QCOMPARE(tc.toString(), QString("0.5s/move"));
        QVERIFY(!TimeControl::parse("five minutes", tc));
        QVERIFY(!TimeControl::parse("0+1", tc));
        QCOMPARE(formatClock(300000), QString("5:00"));
        QCOMPARE(formatClock(61000), QString("1:01"));
        QCOMPARE(formatClock(9870), QString("0:09.8"));
        QCOMPARE(formatClock(-5), QString("0:00.0"));
        QCOMPARE(formatClock(3723000), QString("1:02:03"));
    }

    void engineStore()
    {
        QString path = tmp.filePath("store/engines.json");
        EngineStore store(path);
        QVERIFY(store.load());
        QVERIFY(QFileInfo::exists(path));  // first run writes the preloaded list
        store.engines().clear();
        store.engines() << EngineConfig{"Test", "/bin/true", {"--x"}, "/tmp", {{"Hash", "32"}}};
        QVERIFY(store.save());
        EngineStore again(path);
        QVERIFY(again.load());
        QCOMPARE(again.engines().size(), 1);
        const EngineConfig *e = again.find("Test");
        QVERIFY(e);
        QCOMPARE(e->arguments, QStringList{"--x"});
        QCOMPARE(e->options.value("Hash"), QString("32"));
        QCOMPARE(e->effectiveWorkingDirectory(), QString("/tmp"));
    }

    void evaluation()
    {
        SearchInfo i;
        i.hasScore = true;
        i.score = 120;
        auto e = Evaluation::fromInfo(i, Black);  // Black's engine says +1.20 for Black
        QVERIFY(e && !e->mate);
        QCOMPARE(e->value, -120);
        QCOMPARE(e->text(), QString("-1.20"));
        QVERIFY(e->whiteShare() < 0.5);
        i.mate = true;
        i.score = 3;
        QCOMPARE(Evaluation::fromInfo(i, White)->text(), QString("M3"));
        QCOMPARE(Evaluation::fromInfo(i, White)->whiteShare(), 1.0);
        QCOMPARE(Evaluation::fromInfo(i, Black)->text(), QString("-M3"));
        i.score = 0;  // "mate 0": the side to move is mated
        QCOMPARE(Evaluation::fromInfo(i, White)->whiteShare(), 0.0);
        QCOMPARE((Evaluation{false, 0}.whiteShare()), 0.5);
        QVERIFY(qAbs(Evaluation{false, 300}.whiteShare() - 0.75) < 0.02);
        QVERIFY(qAbs(Evaluation{false, 100}.whiteShare() - 0.59) < 0.02);
        i.hasScore = false;
        QVERIFY(!Evaluation::fromInfo(i, White));
    }

    void verxhessDefaults()
    {
        auto vx = installed("VerXhess");
        if (!vx)
            QSKIP("VerXhess not installed");
        QCOMPARE(vx->options.value("Threads"), QString("4"));
        QCOMPARE(vx->options.value("Hash"), QString("512"));
    }

    void detectsInstalledEngines()
    {
        QStringList names;
        for (const EngineConfig &e : EngineStore::detectDefaults())
            names << e.name + " = " + e.command;
        qInfo().noquote() << "detected:" << names.join(", ");
        if (names.isEmpty())
            QSKIP("no known engines installed");
    }

    void rawEngineHandshakeAndSearch()
    {
        auto vx = installed("VerXhess");
        if (!vx)
            QSKIP("VerXhess not installed");
        UciEngine e(*vx);
        QSignalSpy ready(&e, &UciEngine::ready);
        QSignalSpy best(&e, &UciEngine::bestMove);
        QSignalSpy sent(&e, &UciEngine::lineSent);
        e.start({{"Hash", "16"}, {"NoSuchOption", "1"}});
        QVERIFY(ready.wait(10000));
        QVERIFY(!e.options().isEmpty());
        QVERIFY(!e.idName().isEmpty());
        QStringList sentLines;
        for (const auto &args : sent)
            sentLines << args.at(0).toString();
        QVERIFY(sentLines.contains("setoption name Hash value 16"));
        QVERIFY(!sentLines.join('\n').contains("NoSuchOption"));  // undeclared options are skipped
        e.go("position startpos moves e2e4", "go movetime 200");
        QVERIFY(best.wait(5000));
        Move m = Move::fromUci(best.at(0).at(0).toString().toStdString());
        QVERIFY(Position().after(Move::fromUci("e2e4")).isLegal(m));
    }

    void savedOptionsAreSentAtStart()
    {
        EngineConfig cfg = fakeEngine("Configured", "echo 'bestmove 0000'");
        cfg.options = {{"Style", "Wild"}, {"Clear Hash", ""}, {"Gone", "1"}};
        UciEngine e(cfg);
        QSignalSpy ready(&e, &UciEngine::ready);
        QSignalSpy sent(&e, &UciEngine::lineSent);
        e.start();
        QVERIFY(ready.wait(5000));
        QStringList lines;
        for (const auto &args : sent)
            lines << args.at(0).toString();
        QVERIFY(lines.contains("setoption name Style value Wild"));
        QVERIFY(lines.contains("setoption name Clear Hash"));  // button: pressed, no value
        QVERIFY(!lines.join('\n').contains("Gone"));          // no longer declared: skipped
        // Options come before "isready", so the engine has them before the first search.
        QVERIFY(lines.indexOf("setoption name Style value Wild") < lines.indexOf("isready"));
    }

    void humanVsVerXhess()
    {
        auto vx = installed("VerXhess");
        if (!vx)
            QSKIP("VerXhess not installed");
        GameController c;
        QSignalSpy moves(&c, &GameController::movesChanged);
        c.newGame(humanVs(*vx, White, TimeControl::moveTime(200)));
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 10000);
        QCOMPARE(c.playerName(White), QString("You"));
        QCOMPARE(c.playerName(Black), QString("VerXhess"));
        QVERIFY(c.playHumanMove(Move::fromUci("e2e4")));
        QVERIFY(c.humanMoves().empty());  // engine's turn now
        QVERIFY(!c.playHumanMove(Move::fromUci("d2d4")));
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 2, 5000);
        QVERIFY(!c.humanMoves().empty());
        QVERIFY(c.isRunning());
    }

    void humanAsBlackVsStockfishWithClock()
    {
        auto sf = installed("Stockfish");
        if (!sf)
            QSKIP("Stockfish not installed");
        GameController c;
        QSignalSpy info(&c, &GameController::engineInfo);
        c.newGame(humanVs(*sf, Black, TimeControl::clock(60000, 1000)));
        // Stockfish moves first; its clock runs, then gains the increment.
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 1, 10000);
        QVERIFY(c.remainingMs(White) > 55000);
        QVERIFY(c.remainingMs(White) <= 61000);
        QVERIFY(info.count() > 0);
        QVERIFY(c.isClockRunning(Black));
        QVERIFY(!c.humanMoves().empty());
    }

    void humanFlagsOnTime()
    {
        GameController c;
        GameSetup s;  // You vs You, 0.3 s each
        s.timeControl = TimeControl::clock(300, 0);
        c.newGame(s);
        QVERIFY(c.isClockRunning(White));
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 3000);
        QVERIFY(c.game().termination() == Termination::Timeout);
        QVERIFY(c.game().result() == Result::BlackWins);
        QCOMPARE(c.statusText(), QString("0-1  ·  Black wins by time forfeit"));
    }

    void timeoutAgainstLoneKingIsDraw()
    {
        GameController c;
        GameSetup s;
        s.start.setFen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1");  // Black has only a king
        s.timeControl = TimeControl::clock(300, 0);
        c.newGame(s);
        QVERIFY(c.playHumanMove(Move::fromUci("a1a2")));
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 3000);  // Black never moves and flags
        QVERIFY(c.game().termination() == Termination::Timeout);
        QVERIFY(c.game().result() == Result::WhiteWins);    // Black lost on time, White can mate

        c.newGame(s);  // now White flags; Black has only a king: draw
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 3000);
        QVERIFY(c.game().result() == Result::Draw);
    }

    void illegalEngineMoveLoses()
    {
        GameController c;
        QSignalSpy msg(&c, &GameController::message);
        c.newGame(humanVs(fakeEngine("Cheater", "echo 'info depth 1 score cp 5 pv e7e4'; echo 'bestmove e7e4'"),
                          White, TimeControl::moveTime(100)));
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 5000);
        QVERIFY(c.playHumanMove(Move::fromUci("e2e4")));
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 5000);
        QVERIFY(c.game().termination() == Termination::IllegalMove);
        QVERIFY(c.game().result() == Result::WhiteWins);
        QCOMPARE(c.statusText(), QString("1-0  ·  You win by illegal move"));
        QVERIFY(msg.count() >= 1);
    }

    void crashingEngineLoses()
    {
        GameController c;
        c.newGame(humanVs(fakeEngine("Crasher", "exit 3"), Black, TimeControl::moveTime(100)));
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 5000);
        QVERIFY(c.game().termination() == Termination::EngineError);
        QVERIFY(c.game().result() == Result::BlackWins);
    }

    void hungEngineForfeitsInFixedTimeGames()
    {
        GameController c;
        c.newGame(humanVs(fakeEngine("Sleeper", ":"), Black, TimeControl::moveTime(100)));
        // 100 ms move time + 5 s grace.
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 8000);
        QVERIFY(c.game().termination() == Termination::Timeout);
        QVERIFY(c.game().result() == Result::BlackWins);
    }

    void engineVsEngine()
    {
        auto vx = installed("VerXhess");
        auto sf = installed("Stockfish");
        if (!vx || !sf)
            QSKIP("needs VerXhess and Stockfish");
        GameController c;
        QSignalSpy lines(&c, &GameController::engineLine);
        GameSetup s;
        s.engines[White] = vx;
        s.engines[Black] = sf;
        s.timeControl = TimeControl::clock(20000, 50);
        c.newGame(s);
        QVERIFY(c.mode() == GameController::Mode::EngineVsEngine);
        QTRY_VERIFY_WITH_TIMEOUT(c.game().plyCount() >= 10 || c.game().isOver(), 30000);
        QVERIFY(c.humanMoves().empty());  // nobody human to move, ever
        // Engine moves keep the search they were based on. Book or "signature" moves
        // (VerXhess' first move) come without a search, so not every ply has one.
        int withInfo = 0;
        for (int ply = 1; ply <= 10; ++ply)
            withInfo += c.moveInfo(ply).has_value();
        QVERIFY2(withInfo >= 7, qPrintable(QString("only %1 of 10 moves have search info").arg(withInfo)));
        // Both sides talked, and the debug signal says which side each line belongs to.
        bool white = false, black = false;
        for (const auto &args : lines) {
            Color side = args.at(0).value<Color>();
            QString engine = args.at(1).toString();
            white |= side == White && engine == "VerXhess";
            black |= side == Black && engine == "Stockfish";
        }
        QVERIFY(white && black);
        // VerXhess gets its configured options.
        bool threads = false;
        for (const auto &args : lines)
            threads |= args.at(2).toBool() && args.at(3).toString() == "setoption name Threads value 4";
        QVERIFY(threads);
        c.stopGame();

        // The PGN has the players, time control, and "eval/depth time" comments,
        // and our own reader replays it to the same position.
        PgnGame pgn = c.toPgn();
        QCOMPARE(QString::fromStdString(pgn.tag("White")), QString("VerXhess"));
        QCOMPARE(QString::fromStdString(pgn.tag("Black")), QString("Stockfish"));
        QCOMPARE(QString::fromStdString(pgn.tag("TimeControl")), QString("20+0.05"));
        const QString text = c.pgnText();
        if (qEnvironmentVariableIsSet("VERXGINE_PRINT_PGN"))
            qInfo().noquote() << "\n" + text;
        QVERIFY(text.contains("[Result \"*\"]"));
        QVERIFY(text.contains("[Termination \"adjourned\"]"));
        QVERIFY(QRegularExpression(R"(\{[+-]\d+\.\d\d/\d+ \d+\.\d+s\})").match(text).hasMatch());
        std::vector<PgnGame> back;
        std::string error;
        QVERIFY2(readPgn(text.toStdString(), back, &error), error.c_str());
        QCOMPARE(back.size(), size_t(1));
        QCOMPARE(back[0].game.plyCount(), c.game().plyCount());
        QCOMPARE(back[0].game.position().fen(), c.game().position().fen());
        QVERIFY(c.suggestedFileName().startsWith("VerXhess_vs_Stockfish_"));
        QVERIFY(c.suggestedFileName().endsWith(".pgn"));
    }

    void humanGamePgn()
    {
        GameController c;
        c.newGame();
        for (const char *m : {"f2f3", "e7e5", "g2g4", "d8h4"})
            QVERIFY(c.playHumanMove(Move::fromUci(m)));
        const QString text = c.pgnText();
        QVERIFY(text.contains("[White \"Human\"]"));
        QVERIFY(text.contains("[Result \"0-1\"]"));
        QVERIFY(text.contains("[Termination \"checkmate\"]"));
        QVERIFY(text.contains("[TimeControl \"-\"]"));
        QVERIFY(text.contains("1. f3 e5 2. g4 Qh4# 0-1"));  // no comments on human moves
        QVERIFY(!text.contains('{'));
    }

    static GameSetup anarchyFrom(const char *fen)
    {
        GameSetup s;
        s.start.setFen(fen);
        s.anarchy = true;
        return s;
    }

    void anarchyHumanIllegalMoves()
    {
        GameController c;
        c.newGame(anarchyFrom(Position::StartFen));
        QVERIFY(c.humanCanMoveFreely());
        QVERIFY(c.playHumanMove(Move::fromUci("b1h7")));  // knight flies across, takes a pawn
        QVERIFY(!c.game().moves().back().legal);
        QCOMPARE(QString::fromStdString(c.game().moves().back().san), QString("Nb1xh7"));
        QVERIFY(c.playHumanMove(Move::fromUci("e7e5")));   // a legal reply stays legal
        QVERIFY(c.game().moves().back().legal);
        QVERIFY(!c.playHumanMove(Move::fromUci("e5e4")));  // not White's piece
        QVERIFY(!c.playHumanMove(Move::fromUci("c3c4")));  // empty square
        QVERIFY(!c.playHumanMove(Move::fromUci("a2a2")));  // going nowhere
        QVERIFY(c.statusText().startsWith("Anarchy"));

        // Without anarchy the same knight jump is refused.
        GameController normal;
        normal.newGame();
        QVERIFY(!normal.playHumanMove(Move::fromUci("b1h7")));
    }

    void anarchyPawnBecomesQueen()
    {
        GameController c;
        c.newGame(anarchyFrom("4k3/8/8/8/8/8/P7/4K3 w - - 0 1"));
        QVERIFY(c.playHumanMove(Move::fromUci("a2a8")));
        QCOMPARE(c.game().position().at(parseSquare("a8")), WQueen);
    }

    void anarchyRefereeCapturesHangingKing()
    {
        // White's king is in check from the queen on d2; White ignores it.
        GameController c;
        c.newGame(anarchyFrom("4k3/8/8/8/8/8/3q4/R3K3 w - - 0 1"));
        QVERIFY(c.playHumanMove(Move::fromUci("a1a7")));
        QVERIFY(c.game().isOver());
        QVERIFY(c.game().termination() == Termination::KingCaptured);
        QVERIFY(c.game().result() == Result::BlackWins);
        QCOMPARE(c.game().plyCount(), 2);
        QVERIFY(c.isRefereeMove(2));
        QCOMPARE(c.game().moves().back().move.uci(), std::string("d2e1"));
        QVERIFY(c.pgnText().contains("{referee captures the hanging king}"));
        QVERIFY(c.pgnText().contains("[Variant \"VerXgine anarchy\"]"));
    }

    void anarchyRefereeActsBeforeTheEngine()
    {
        // The engine would crash when asked to move; the referee must end the game first.
        GameController c;
        GameSetup s = anarchyFrom("4k3/8/8/8/8/8/3q4/R3K3 w - - 0 1");
        s.engines[Black] = fakeEngine("Fragile", "exit 3");
        s.timeControl = TimeControl::moveTime(100);
        c.newGame(s);
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 5000);
        QVERIFY(c.playHumanMove(Move::fromUci("a1a7")));
        QVERIFY(c.game().termination() == Termination::KingCaptured);
        QTest::qWait(200);
        QVERIFY(c.game().termination() == Termination::KingCaptured);  // not "engine error"
    }

    void anarchyNoKing()
    {
        GameController own;  // White takes its own king
        own.newGame(anarchyFrom("4k3/8/8/8/8/8/8/3QK3 w - - 0 1"));
        QVERIFY(own.playHumanMove(Move::fromUci("d1e1")));
        QVERIFY(own.game().termination() == Termination::NoKing);
        QVERIFY(own.game().result() == Result::BlackWins);

        GameController direct;  // White's queen teleports onto the black king
        direct.newGame(anarchyFrom("4k3/8/8/8/8/8/8/4K2Q w - - 0 1"));
        QVERIFY(direct.playHumanMove(Move::fromUci("h1e8")));
        QVERIFY(direct.game().termination() == Termination::KingCaptured);
        QVERIFY(direct.game().result() == Result::WhiteWins);
        QCOMPARE(direct.statusText(), QString("1-0  ·  White wins by king captured"));
    }

    void anarchyEngineIllegalMoveIsPlayed()
    {
        // After 1. e4 this engine "plays" e7-e4, a pawn jumping three squares onto e4.
        GameController c;
        QSignalSpy lines(&c, &GameController::engineLine);
        GameSetup s = anarchyFrom(Position::StartFen);
        s.engines[Black] = fakeEngine("Anarchist", "echo 'bestmove e7e4'");
        s.timeControl = TimeControl::moveTime(100);
        c.newGame(s);
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 5000);
        QVERIFY(c.playHumanMove(Move::fromUci("e2e4")));
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 2, 5000);
        QVERIFY(!c.game().isOver());
        QVERIFY(!c.game().moves().back().legal);
        QCOMPARE(QString::fromStdString(c.game().moves().back().san), QString("e7xe4"));
        QVERIFY(c.humanCanMoveFreely());
        // Engines only ever get FENs, never a move list.
        QStringList positions;
        for (const auto &args : lines)
            if (args.at(2).toBool() && args.at(3).toString().startsWith("position"))
                positions << args.at(3).toString();
        QVERIFY(!positions.isEmpty());
        for (const QString &p : positions)
            QVERIFY2(p.startsWith("position fen ") && !p.contains(" moves"), qPrintable(p));
        // After its own move the engine was told the new position too.
        QVERIFY(positions.contains("position fen " + QString::fromStdString(c.game().position().fen())));
    }

    void anarchyUnplayableMoveLoses()
    {
        GameController c;
        GameSetup s = anarchyFrom(Position::StartFen);
        s.engines[Black] = fakeEngine("Ghost", "echo 'bestmove e5e4'");  // no piece on e5
        s.timeControl = TimeControl::moveTime(100);
        c.newGame(s);
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 5000);
        QVERIFY(c.playHumanMove(Move::fromUci("d2d4")));
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver(), 5000);
        QVERIFY(c.game().termination() == Termination::IllegalMove);
        QVERIFY(c.game().result() == Result::WhiteWins);
    }

    void anarchyBlunderbussGame()
    {
        auto bb = installed("Blunderbuss");
        if (!bb)
            QSKIP("Blunderbuss not installed");
        GameController c;
        QSignalSpy lines(&c, &GameController::engineLine);
        GameSetup s = anarchyFrom(Position::StartFen);
        s.engines[White] = bb;
        s.engines[Black] = bb;
        s.timeControl = TimeControl::moveTime(30);
        c.newGame(s);
        QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver() || c.game().plyCount() >= 60, 60000);
        int illegal = 0;
        for (const PlayedMove &pm : c.game().moves())
            illegal += !pm.legal;
        qInfo().noquote() << QStringLiteral("Blunderbuss vs Blunderbuss: %1 plies, %2 illegal, %3")
                                 .arg(c.game().plyCount()).arg(illegal).arg(c.statusText());
        bool override = false;
        for (const auto &args : lines)
            override |= args.at(2).toBool() && args.at(3).toString() == "setoption name IllegalEndsGame value true";
        QVERIFY(override);
        c.stopGame();
    }

    // Opt-in soak test (VERXGINE_ANARCHY_SOAK=games): real engines against
    // Blunderbuss in anarchy. Nothing may end in "engine error": that would mean
    // VerXgine handed an engine a position it cannot read.
    void anarchySoak()
    {
        const int games = qEnvironmentVariableIntValue("VERXGINE_ANARCHY_SOAK");
        if (games <= 0)
            QSKIP("set VERXGINE_ANARCHY_SOAK=<games> to run");
        auto bb = installed("Blunderbuss");
        QList<EngineConfig> opponents;
        for (const char *n : {"VerXhess", "Stockfish"})
            if (auto e = installed(n))
                opponents << *e;
        if (!bb || opponents.isEmpty())
            QSKIP("needs Blunderbuss and VerXhess or Stockfish");
        for (int g = 0; g < games; ++g) {
            GameController c;
            QStringList problems;
            connect(&c, &GameController::message, &c, [&](const QString &m) { problems << m; });
            GameSetup s = anarchyFrom(Position::StartFen);
            Color bbSide = g % 2 ? White : Black;
            s.engines[bbSide] = bb;
            s.engines[opposite(bbSide)] = opponents[(g / 2) % opponents.size()];
            s.timeControl = TimeControl::moveTime(40);
            c.newGame(s);
            QTRY_VERIFY_WITH_TIMEOUT(c.game().isOver() || c.game().plyCount() >= 150, 120000);
            int illegal = 0;
            for (const PlayedMove &pm : c.game().moves())
                illegal += !pm.legal;
            qInfo().noquote() << QStringLiteral("game %1: %2 vs %3, %4 plies, %5 illegal: %6 %7")
                                     .arg(g + 1).arg(c.playerName(White), c.playerName(Black))
                                     .arg(c.game().plyCount()).arg(illegal).arg(c.statusText(), problems.join("; "));
            QVERIFY2(c.game().termination() != Termination::EngineError, qPrintable(c.pgnText()));
            c.stopGame();
        }
    }

    void searchTreeParse()
    {
        auto t = SearchTree::parse(R"(vxtree {"depth":11,"score":26,"nodes":[[-1,"",26,0,120860,0],)"
                                   R"([0,"b1c3",-26,0,46362,1],[1,"g8f6",26,0,30040,2],[0,"d2d4",-30,1,500,1]]})");
        QVERIFY(t);
        QCOMPARE(t->depth, 11);
        QCOMPARE(int(t->nodes.size()), 4);
        QCOMPARE(t->nodes[1].move, QString("b1c3"));
        QCOMPARE(t->nodes[3].bound, 1);
        // Scores flip to the engine's side on odd plies.
        QCOMPARE(t->engineScore(1), 26);
        QCOMPARE(t->engineScore(2), 26);
        QCOMPARE(t->engineScore(3), 30);
        // Cut-off or broken lines are ignored, not crashes.
        QVERIFY(!SearchTree::parse(R"(vxtree {"depth":11,"score":26,"nodes":[[-1,"",26,0,1)"));
        QVERIFY(!SearchTree::parse(R"(vxtree {"depth":1,"score":0,"nodes":[[3,"e2e4",0,0,1,1]]})"));
        QVERIFY(!SearchTree::parse("something else"));
    }

    void searchTreeFromVerXhess()
    {
        auto vx = installed("VerXhess");
        if (!vx)
            QSKIP("VerXhess not installed");
        GameController c;
        QStringList sent;
        int trees = 0, biggest = 0;
        connect(&c, &GameController::engineLine, &c, [&](Color, const QString &, bool out, const QString &l) {
            if (out)
                sent << l;
        });
        connect(&c, &GameController::engineInfo, &c, [&](Color, const SearchInfo &i) {
            if (auto t = SearchTree::parse(i.string)) {
                ++trees;
                biggest = qMax(biggest, int(t->nodes.size()));
            }
        });
        c.setSearchTree(true);
        GameSetup s;
        // Out of VerXhess's opening book, so it really searches.
        s.start.setFen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
        s.engines[White] = vx;
        s.timeControl = TimeControl::moveTime(300);
        c.newGame(s);
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 1, 10000);
        QVERIFY(sent.contains("setoption name ShowTree value true"));
        QVERIFY2(trees >= 3 && biggest > 20, qPrintable(QStringLiteral("%1 trees, biggest %2").arg(trees).arg(biggest)));

        // Turned off between searches: sent before the next "go", never during one.
        c.setSearchTree(false);
        QVERIFY(c.playHumanMove(c.game().position().legalMoves().front()));
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 3, 10000);
        const int off = int(sent.indexOf("setoption name ShowTree value false"));
        QVERIFY(off > 0);
        QVERIFY(sent.mid(off + 1).join('\n').contains("go movetime"));
        const int before = trees;
        QVERIFY(c.playHumanMove(c.game().position().legalMoves().front()));
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 5, 10000);
        QCOMPARE(trees, before);  // no more trees once it is off
        c.stopGame();
    }

    void matchBookkeepingAndElo()
    {
        // Elo: 70 % is the textbook +147; an even score is 0; no finite value for 100 %.
        EloEstimate e = EloEstimate::fromScore(6, 2, 2);
        QVERIFY(e.valid);
        QCOMPARE(qRound(e.elo * 10), 1472);
        QCOMPARE(qRound(e.margin * 10), 2687);
        QCOMPARE(qRound(e.los * 1000), 921);
        QCOMPARE(e.text(), QString("+147 ± 269"));
        e = EloEstimate::fromScore(3, 4, 3);
        QCOMPARE(qRound(e.elo), 0);
        QCOMPARE(qRound(e.margin * 10), 1817);
        QCOMPARE(e.los, 0.5);
        e = EloEstimate::fromScore(10, 30, 20);
        QCOMPARE(qRound(e.elo * 10), -585);
        QCOMPARE(e.text(), QString("-58 ± 63"));  // -58.45
        QVERIFY(!EloEstimate::fromScore(0, 0, 0).valid);
        QVERIFY(!EloEstimate::fromScore(5, 0, 0).valid);
        QCOMPARE(EloEstimate::fromScore(5, 0, 0).text(), QString("—"));
        QCOMPARE(qRound(EloEstimate::fromScore(5, 0, 0).los * 1000), 987);

        // Openings: EPD opcodes and counters ignored, comments and broken lines skipped.
        QFile f(tmp.filePath("o.epd"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("# two good ones\n"
                "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - bm Nf3; id \"open\";\n"
                "\n"
                "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2\n"
                "not a position\n"
                "4k3/8/8/8/8/8/8/P3K3 w - -\n");  // a pawn on the first rank
        f.close();
        std::vector<Position> openings;
        QString error;
        int skipped = 0;
        QVERIFY(Match::readOpenings(f.fileName(), openings, &error, &skipped));
        QCOMPARE(int(openings.size()), 2);
        QCOMPARE(skipped, 2);
        QVERIFY(!Match::readOpenings(tmp.filePath("missing.epd"), openings, &error));
        QVERIFY(error.contains("cannot read"));

        // Colors alternate; each opening twice, once per color; same names kept apart.
        Match::readOpenings(f.fileName(), openings, &error);
        MatchSetup ms;
        ms.engines[0] = EngineConfig{"Same", "/bin/true", {}, {}, {}};
        ms.engines[1] = ms.engines[0];
        ms.games = 5;
        ms.openings = openings;
        Match m(ms);
        QCOMPARE(m.name(0), QString("Same"));
        QCOMPARE(m.name(1), QString("Same (2)"));
        const Result results[] = {Result::WhiteWins, Result::WhiteWins, Result::Draw, Result::BlackWins, Result::WhiteWins};
        for (int g = 0; g < 5; ++g) {
            const GameSetup gs = m.nextGame();
            QCOMPARE(gs.engines[White]->name, g % 2 ? QString("Same (2)") : QString("Same"));
            QCOMPARE(gs.start.fen(), openings[(g / 2) % 2].fen());
            QCOMPARE(gs.round, QString::number(g + 1));
            QCOMPARE(gs.event, QString("VerXgine match"));
            QVERIFY(!m.record(Result::Unfinished, Termination::Adjourned, 3));  // not counted
            QVERIFY(m.record(results[g], Termination::Checkmate, 40));
        }
        // A: White in games 1, 3, 5 -> won 1, drew 3, won 5; Black in 2 (lost), 4 (won).
        QCOMPARE(m.wins(), 3);
        QCOMPARE(m.draws(), 1);
        QCOMPARE(m.losses(), 1);
        QCOMPARE(m.points(), 3.5);
        QVERIFY(m.isFinished());
        QVERIFY(!m.record(Result::Draw, Termination::Stalemate, 1));
    }

    void engineHungOnStopIsRestarted()
    {
        // "Deaf" thinks forever and ignores "stop"; each start is counted in a file.
        const QString starts = tmp.filePath("deaf-starts");
        EngineConfig cfg = fakeEngine("Deaf", "echo 'info depth 1 score cp 5 pv e2e4'");
        {
            QFile f(cfg.command);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QByteArray script = f.readAll();
            f.close();
            script.replace("#!/bin/bash\n", "#!/bin/bash\necho x >> '" + starts.toUtf8() + "'\n");
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(script);
        }
        UciEngine e(cfg);
        e.setStopTimeout(300);
        QStringList restarted, failed;
        QList<SearchInfo> infos;
        int readies = 0;
        connect(&e, &UciEngine::restarted, &e, [&](const QString &r) { restarted << r; });
        connect(&e, &UciEngine::failed, &e, [&](const QString &r) { failed << r; });
        connect(&e, &UciEngine::ready, &e, [&] { ++readies; });
        connect(&e, &UciEngine::info, &e, [&](const SearchInfo &i) { infos << i; });
        QStringList gos;
        connect(&e, &UciEngine::lineSent, &e, [&](const QString &l) {
            if (l.startsWith("go") || l.startsWith("position"))
                gos << l;
        });
        e.start();
        e.go("position startpos", "go infinite");
        QTRY_VERIFY_WITH_TIMEOUT(e.state() == UciEngine::State::Thinking && !infos.isEmpty(), 5000);
        QElapsedTimer t;
        t.start();
        e.stop();
        e.go("position startpos moves e2e4", "go infinite");  // waits for the stop
        QTRY_COMPARE_WITH_TIMEOUT(restarted.size(), 1, 3000);
        QVERIFY2(t.elapsed() >= 250 && t.elapsed() < 1500, qPrintable(QString::number(t.elapsed())));
        QVERIFY(restarted[0].contains("restarted"));
        // The new process gets the queued search, and nothing failed.
        QTRY_VERIFY_WITH_TIMEOUT(e.state() == UciEngine::State::Thinking && gos.size() == 4, 5000);
        QCOMPARE(gos[2], QString("position startpos moves e2e4"));
        QFile f(starts);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll().count('x'), 2);
        QVERIFY(failed.isEmpty());
        QCOMPARE(readies, 1);
        QCOMPARE(e.restarts(), 1);
        // An engine that does answer is never restarted.
        auto vx = installed("VerXhess");
        if (!vx)
            return;
        UciEngine good(*vx);
        int goodRestarts = 0;
        connect(&good, &UciEngine::restarted, &good, [&] { ++goodRestarts; });
        good.start();
        for (int i = 0; i < 5; ++i) {
            good.go("position fen r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3", "go infinite");
            QTRY_VERIFY_WITH_TIMEOUT(good.state() == UciEngine::State::Thinking, 5000);
            QTest::qWait(200);
            good.stop();
            QTRY_COMPARE_WITH_TIMEOUT(good.state(), UciEngine::State::Idle, 900);
        }
        QCOMPARE(goodRestarts, 0);
    }

    void analyzerFollowsThePosition()
    {
        auto vx = installed("VerXhess");
        if (!vx)
            QSKIP("VerXhess not installed");
        Analyzer an;
        QList<SearchInfo> infos;
        QStringList paused, sent;
        connect(&an, &Analyzer::info, &an, [&](const SearchInfo &i) { infos << i; });
        connect(&an, &Analyzer::paused, &an, [&](const QString &r) { paused << r; });
        connect(&an, &Analyzer::engineLine, &an, [&](const QString &, bool out, const QString &l) {
            if (out)
                sent << l;
        });
        Position a;
        a.setFen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
        an.start(*vx);
        an.setPosition(a);
        QTRY_VERIFY_WITH_TIMEOUT(!infos.isEmpty() && infos.last().depth >= 8, 10000);
        QVERIFY(sent.contains("go infinite"));

        // Several positions in quick succession (like holding the arrow key): only lines
        // for the last one may come through, and every one of them is legal there.
        const char *fens[] = {
            "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
            "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2",
            "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
        };
        for (const char *f : fens) {
            Position p;
            p.setFen(f);
            an.setPosition(p);
            QTest::qWait(30);
        }
        infos.clear();
        QTRY_VERIFY_WITH_TIMEOUT(!infos.isEmpty() && infos.last().depth >= 6, 10000);
        for (const SearchInfo &i : infos)
            if (!i.pv.isEmpty())
                QVERIFY2(an.position().isLegal(Move::fromUci(i.pv.first().toStdString())), qPrintable(i.pv.first()));
        QVERIFY(!sent.contains("stop") || sent.count("go infinite") >= 2);

        // Positions an engine must not get: mate, and not legal chess.
        const int gos = int(sent.count("go infinite"));
        Position mate;
        mate.setFen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
        an.setPosition(mate);
        QTRY_COMPARE_WITH_TIMEOUT(paused.value(0), QString("checkmate"), 3000);
        Position noKing;
        QVERIFY(noKing.setFen("4k3/8/8/8/8/8/8/P3K3 w - - 0 1"));  // a white pawn on the first rank
        QVERIFY(!noKing.problem().empty());
        an.setPosition(noKing);
        QTRY_VERIFY2_WITH_TIMEOUT(paused.size() == 2 && paused[1].startsWith("not legal chess"), qPrintable(paused.join(" | ")), 3000);
        QTest::qWait(300);
        QCOMPARE(int(sent.count("go infinite")), gos);
        QVERIFY(sent.last() == "stop" || !sent.last().startsWith("go"));
        an.stop();
        QVERIFY(!an.isRunning());
    }

    void stopGameAndNewGameDuringSearch()
    {
        auto sf = installed("Stockfish");
        if (!sf)
            QSKIP("Stockfish not installed");
        GameController c;
        c.newGame(humanVs(*sf, Black, TimeControl::moveTime(3000)));
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 10000);
        c.stopGame();  // mid-search
        QVERIFY(!c.isRunning());
        QVERIFY(c.statusText().contains("stopped"));
        c.newGame(humanVs(*sf, White, TimeControl::moveTime(100)));
        QTRY_VERIFY_WITH_TIMEOUT(!c.isStartingEngines(), 10000);
        QVERIFY(c.playHumanMove(Move::fromUci("d2d4")));
        QTRY_COMPARE_WITH_TIMEOUT(c.game().plyCount(), 2, 5000);
    }
};

QTEST_MAIN(EngineTest)
#include "engine_test.moc"
