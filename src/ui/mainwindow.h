// Main window: board in the center, game info on the right, engine debug at the bottom.
#pragma once

#include <QMainWindow>

class BoardWidget;
class QDockWidget;
class QLabel;
class QListWidget;
class QPlainTextEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void createMenus();
    QWidget *createSidePanel();
    void showAbout();

    BoardWidget *board_ = nullptr;
    QWidget *sidePanel_ = nullptr;
    QLabel *whiteClock_ = nullptr;
    QLabel *blackClock_ = nullptr;
    QListWidget *moveList_ = nullptr;
    QPlainTextEdit *engineOutput_ = nullptr;
    QDockWidget *debugDock_ = nullptr;
    QPlainTextEdit *debugLog_ = nullptr;
};
