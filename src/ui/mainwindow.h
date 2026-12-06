// Main window: board in the center, game info on the right, engine debug at the bottom.
#pragma once

#include <QMainWindow>

class BoardWidget;
class GameController;
class MoveListWidget;
class QDockWidget;
class QLabel;
class QPlainTextEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void createMenus();
    QWidget *createSidePanel();
    QWidget *createNavigationBar();
    void showAbout();

    void onMovesChanged();
    void refreshView();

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
};
