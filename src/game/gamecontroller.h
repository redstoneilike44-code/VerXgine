// Runs a game: whose turn it is, asking engines for moves, the clocks, and the
// result. The UI only talks to the game through this class.
#pragma once

#include "chess/game.h"
#include "chess/pgn.h"
#include "game/timecontrol.h"
#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QSet>
#include <QString>

#include <array>
#include <optional>

class QTimer;

struct GameSetup {
    chess::Position start;
    // Per color (index chess::White / chess::Black): an engine, or nobody = a human.
    std::array<std::optional<EngineConfig>, 2> engines;
    TimeControl timeControl;
    bool anarchy = false;
    // PGN tags; empty: "VerXgine game" and "-".
    QString event, round;

    bool isHuman(chess::Color c) const { return !engines[c].has_value(); }
};

class GameController : public QObject {
    Q_OBJECT
public:
    enum class Mode { HumanVsHuman, HumanVsEngine, EngineVsEngine };

    explicit GameController(QObject *parent = nullptr);
    ~GameController() override;

    const chess::Game &game() const { return game_; }
    const GameSetup &setup() const { return setup_; }
    Mode mode() const;

    void newGame(const GameSetup &setup);
    void newGame(const chess::Position &start = chess::Position());  // You vs You, no clock
    // Ends a running game without a result ("*"), e.g. to stop an engine game.
    void stopGame();
    // Shows a game read from a PGN: browsable, not running. Names, the eval bar
    // (from "+0.35/16" comments) and anarchy marks come from the PGN.
    void loadGame(const chess::PgnGame &pgn);
    bool isLoadedGame() const { return loaded_.has_value(); }
    // The side a "Resign" click gives up for: the human in You vs Engine, the side
    // to move in You vs You; nullopt when nobody can resign now.
    std::optional<chess::Color> resigningSide() const;
    void resign();
    // Asks engines that have VerXhess's ShowTree option to print their search tree
    // (for the Search tree panel). Applies at once to waiting engines, otherwise
    // before their next search; also to every later game.
    void setSearchTree(bool on);
    bool searchTree() const { return searchTree_; }

    bool isRunning() const { return running_; }
    bool isStartingEngines() const { return startingEngines_; }

    // The ply shown on the board. Browsing back never changes the game itself.
    int viewPly() const { return viewPly_; }
    bool isAtLatestPly() const { return viewPly_ == game_.plyCount(); }
    void setViewPly(int ply);

    // Moves the user may make right now; empty while browsing, during an engine's turn,
    // or after the game ends.
    std::vector<chess::Move> humanMoves() const;
    bool playHumanMove(const chess::Move &m);
    // Anarchy mode, human to move: any own piece may go to any other square.
    bool humanCanMoveFreely() const;
    // True for the move at `ply` (1 = first) that the anarchy referee played
    // (capturing a hanging king), as opposed to a player's move.
    bool isRefereeMove(int ply) const { return refereePlies_.contains(ply); }

    QString playerName(chess::Color c) const;  // engine name, "You", or "White"/"Black"
    qint64 remainingMs(chess::Color c) const;  // live clock value
    bool isClockRunning(chess::Color c) const;

    // The engine's last search info for the move that led to `ply` (1 = first move);
    // empty for human moves. Used for the eval bar while browsing, and PGN comments.
    std::optional<SearchInfo> moveInfo(int ply) const;
    // The engine's latest info for the search in progress.
    std::optional<SearchInfo> currentInfo() const;

    // The game as PGN: players, date, time control, result, and for engine moves a
    // comment "eval/depth time" (eval from White's view, as everywhere in VerXgine).
    chess::PgnGame toPgn() const;
    QString pgnText() const;
    // "VerXhess_vs_Stockfish_2026-12-06_1405.pgn"
    QString suggestedFileName() const;

    // "White to move", "1-0 · White wins by checkmate", ...
    QString statusText() const;

signals:
    void movesChanged();  // a move was added or a new game started
    void viewChanged();   // the shown ply changed (also emitted after movesChanged)
    void gameOver();
    void engineInfo(chess::Color side, const SearchInfo &info);
    // Raw UCI traffic for the debug panel; `sent` is true for GUI -> engine.
    void engineLine(chess::Color side, const QString &engine, bool sent, const QString &line);
    void message(const QString &text);  // problems worth telling the user about

private:
    void destroyEngines();
    void startTurn();
    void requestEngineMove();
    void onEngineReady();
    void onBestMove(chess::Color side, const QString &uci);
    void onEngineFailed(chess::Color side, const QString &reason);
    // Applies a move that passed all checks, and hands the turn over.
    void commitMove(const chess::Move &m);
    // Can this move be played in anarchy mode at all? It needs one of the mover's own
    // pieces on `from` and a different `to`; anything else has no meaning on the board.
    bool isPlayableAnarchyMove(const chess::Move &m) const;
    // Anarchy referee, run after every move and before every turn. Ends the game
    // (and returns true) when a side has no king, or captures a hanging king.
    bool runAnarchyReferee();
    // `referee`: the anarchy referee's king capture (no player, no thinking time).
    void appendMove(const chess::Move &m, bool byEngine, bool referee = false);
    bool isHumanTurnNow() const;
    // Stops the mover's clock; returns false if they had already run out of time.
    bool stopClock();
    void checkFlag();
    void finish(chess::Result result, chess::Termination why);
    void loseFor(chess::Color loser, chess::Termination why);
    void sendTreeOption(chess::Color c);
    QString positionCommand() const;
    QString goCommand() const;

    chess::Game game_;
    GameSetup setup_;
    std::array<UciEngine *, 2> engines_{};
    bool running_ = false;
    bool startingEngines_ = false;
    int viewPly_ = 0;

    std::vector<std::optional<SearchInfo>> moveInfo_;  // parallel to game_.moves()
    std::optional<SearchInfo> searchInfo_;              // the running search's latest scored line
    QSet<int> refereePlies_;
    std::optional<chess::PgnGame> loaded_;
    bool searchTree_ = false;
    std::array<bool, 2> treeOptionPending_{};  // ShowTree changed while that engine was thinking  // the PGN as read, for names and saving again
    std::vector<qint64> moveTimes_;  // thinking time per move in ms, parallel to game_.moves()
    QElapsedTimer moveTimer_;         // runs during every turn, with or without a clock
    QDateTime startTime_;
    std::array<qint64, 2> remaining_{};
    QElapsedTimer turnTimer_;
    bool clockRunning_ = false;
    QTimer *flagTimer_ = nullptr;
    QTimer *watchdog_ = nullptr;  // fixed-time games: an engine that never answers forfeits
};
