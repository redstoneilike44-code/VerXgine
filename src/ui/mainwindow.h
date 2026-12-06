// Main window: board in the center, game info on the right, engine debug at the bottom.
#pragma once

#include "game/gamecontroller.h"
#include "ui/evalbar.h"
#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QMainWindow>

#include <array>
#include <optional>

class BoardWidget;
class EngineDebugWidget;
class EngineOutputWidget;
class MoveListWidget;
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

private:
    void createMenus();
    QWidget *createSidePanel();
    QWidget *createNavigationBar();
    void showAbout();
    void showNewGameDialog();
    void savePgn();
    void showEngineManager();
    std::optional<Evaluation> evaluationAt(int ply) const;

    void onMovesChanged();
    void refreshView();
    void updateClocks();
    void onEngineInfo(int side, const SearchInfo &info);
    void showMessage(const QString &text);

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
    QTimer *clockTimer_ = nullptr;
};
