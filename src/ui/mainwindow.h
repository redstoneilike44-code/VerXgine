// Main window: board in the center, game info on the right, engine debug at the bottom.
#pragma once

#include "game/gamecontroller.h"
#include "ui/evalbar.h"
#include "game/analyzer.h"
#include "game/match.h"
#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QMainWindow>

#include <array>
#include <optional>

class BoardWidget;
class EngineDebugWidget;
class EngineOutputWidget;
class MoveListWidget;
class SearchTreeWidget;
class SoundPlayer;
class QAction;
class QDockWidget;
class QLabel;
class QPlainTextEdit;
class QTimer;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // `engineStorePath` lets tests use their own engines.json.
    explicit MainWindow(const QString &engineStorePath = EngineStore::defaultPath(),
                        QWidget *parent = nullptr);

    GameController *controller() const { return controller_; }
    // Starts a game the way the New game dialog does (also sets up the panels).
    void startGame(const GameSetup &setup, chess::Color viewer);
    void setFlipped(bool flipped);  // board, eval bar and clock order together
    // Writes the current game as PGN (what Game -> Save PGN does after its file dialog).
    bool saveGameTo(const QString &path, QString *error) const;
    // Game -> Load PGN without the file dialog; asks which game when the file has several.
    bool loadPgnFile(const QString &path);
    // Game -> Paste FEN without the clipboard. A position that is not legal chess
    // is offered in anarchy mode (`askAnarchy` = false: answer yes without asking).
    bool pasteFen(const QString &fen, bool askAnarchy = true);
    // Where every finished or stopped game is appended (Game -> Save games automatically).
    QString autoSavePath() const { return autoSavePath_; }
    SearchTreeWidget *searchTreeWidget() const { return tree_; }
    SoundPlayer *soundPlayer() const { return sound_; }
    BoardWidget *board() const { return board_; }
    // View -> Pieces / Board: switch and remember.
    void choosePieceSet(const QString &id);
    void chooseBoardTheme(const QString &id);
    // Copies a folder of piece images into the own sets and switches to it.
    bool addPieceSet(const QString &dir);
    // Shows the next move and plays its sound, like the Next button and the Right key.
    void stepForward();
    QDockWidget *searchTreeDock() const { return treeDock_; }

    // Analysis -> Analyze: the analysis engine thinks about the shown position all the time.
    // Refused (false, with a message) while an engine plays a running game.
    bool setAnalysis(bool on);
    bool isAnalyzing() const;
    Analyzer *analyzer() const { return analyzer_; }
    EngineOutputWidget *analysisOutput() const { return analysisOutput_; }
    // The engine Analysis uses: the one chosen in Analysis -> Engine, else VerXhess, else the first.
    std::optional<EngineConfig> analysisEngine() const;
    void chooseAnalysisEngine(const QString &name);

    // Game -> New match: plays the games one after another (Game -> Stop match ends it).
    void startMatch(const MatchSetup &setup);
    void stopMatch(const QString &why);
    bool isMatchRunning() const { return matchRunning_; }
    const std::optional<Match> &match() const { return match_; }
    class MatchWidget *matchWidget() const { return matchWidget_; }
    QDockWidget *matchDock() const { return matchDock_; }
    void setMatchPause(int ms) { matchPauseMs_ = ms; }  // between games; tests use 0

protected:
    void closeEvent(QCloseEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    void createMenus();
    QWidget *createSidePanel();
    QWidget *createNavigationBar();
    void showAbout();
    void showNewGameDialog();
    void savePgn();
    void loadPgn();
    void showLoadedGame();
    void autoSave();
    void updateTitle();
    void showShortcuts();
    void showSoundFolder();
    void fillPiecesMenu(class QMenu *menu);
    void fillBoardMenu(class QMenu *menu);
    void playSoundsForNewMoves();
    void showEngineManager();
    std::optional<Evaluation> evaluationAt(int ply) const;

    void onMovesChanged();
    void refreshView();
    void updateClocks();
    void onEngineInfo(int side, const SearchInfo &info);
    void showMessage(const QString &text);
    bool engineIsPlaying() const;
    void onAnalysisInfo(const SearchInfo &info);
    void fillAnalysisEngineMenu(class QMenu *menu);
    void showMatchDialog();
    void startNextMatchGame();
    void onMatchGameOver();
    void updateMatchPanel(const QString &state = {});

    EngineStore engineStore_;
    GameController *controller_ = nullptr;
    BoardWidget *board_ = nullptr;
    QWidget *sidePanel_ = nullptr;
    QLabel *whiteClock_ = nullptr;
    QLabel *blackClock_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    MoveListWidget *moveList_ = nullptr;
    QVBoxLayout *clockLayout_ = nullptr;
    EvalBar *evalBar_ = nullptr;
    std::array<EngineOutputWidget *, 2> engineOutput_{};
    QLabel *noEngineLabel_ = nullptr;
    QDockWidget *debugDock_ = nullptr;
    EngineDebugWidget *debug_ = nullptr;
    QDockWidget *treeDock_ = nullptr;
    SearchTreeWidget *tree_ = nullptr;
    SoundPlayer *sound_ = nullptr;
    int soundedPlies_ = 0;
    int shownPly_ = -1;  // ply on the board at the last refresh; -1 = a new game, nothing to animate from                  // moves that already made their sound
    std::array<bool, 2> lowTimeWarned_{};   // the warning sounds once per side and game
    QTimer *clockTimer_ = nullptr;
    QAction *resignAction_ = nullptr;
    QAction *autoSaveAction_ = nullptr;
    QString autoSavePath_;

    Analyzer *analyzer_ = nullptr;
    EngineOutputWidget *analysisOutput_ = nullptr;
    QAction *analyzeAction_ = nullptr;
    QAction *hintAction_ = nullptr;
    std::optional<Evaluation> analysisEval_;  // for the analyzed position, newest
    int analysisEvalId_ = -1;                 // the analyzer search it belongs to
    bool analysisTreeOn_ = false;             // the analysis engine was started with ShowTree

    std::optional<Match> match_;
    bool matchRunning_ = false;
    bool matchGameRunning_ = false;   // the game on the board belongs to the match
    bool startingMatchGame_ = false;  // startGame() called by the match itself
    int matchGeneration_ = 0;         // a scheduled next game checks it is still this match
    int matchPauseMs_ = 1500;         // a moment to see the final position
    QDockWidget *matchDock_ = nullptr;
    class MatchWidget *matchWidget_ = nullptr;
    QAction *stopMatchAction_ = nullptr;
};
