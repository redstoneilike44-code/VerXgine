// Main window: board in the center, game info on the right, engine debug at the bottom.
#pragma once

#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QMainWindow>

#include <array>

class BoardWidget;
class GameController;
class MoveListWidget;
class QDockWidget;
class QLabel;
class QPlainTextEdit;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // `engineStorePath` lets tests use their own engines.json.
    explicit MainWindow(const QString &engineStorePath = EngineStore::defaultPath(),
                        QWidget *parent = nullptr);

    GameController *controller() const { return controller_; }

private:
    void createMenus();
    QWidget *createSidePanel();
    QWidget *createNavigationBar();
    void showAbout();
    void showNewGameDialog();

    void onMovesChanged();
    void refreshView();
    void updateClocks();
    void onEngineInfo(int side, const SearchInfo &info);
    void onEngineLine(const QString &engine, bool sent, const QString &line);
    void showMessage(const QString &text);

    EngineStore engineStore_;
    GameController *controller_ = nullptr;
    BoardWidget *board_ = nullptr;
    QWidget *sidePanel_ = nullptr;
    QLabel *whiteClock_ = nullptr;
    QLabel *blackClock_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    MoveListWidget *moveList_ = nullptr;
    QPlainTextEdit *engineOutput_ = nullptr;
    QDockWidget *debugDock_ = nullptr;
    QPlainTextEdit *debugLog_ = nullptr;
    QTimer *clockTimer_ = nullptr;
    std::array<QString, 2> engineLines_;  // latest summary per color
};
