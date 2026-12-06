// "New game" dialog: mode, colors, engines, time control, anarchy.
// The last choices are remembered between runs.
#pragma once

#include "game/gamecontroller.h"

#include <QDialog>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QRadioButton;

class NewGameDialog : public QDialog {
    Q_OBJECT
public:
    NewGameDialog(const QList<EngineConfig> &engines, QWidget *parent = nullptr);

    // Offers "the position on the board" as the start, besides the standard one.
    // `preselect`: choose it by default (e.g. right after Paste FEN).
    void offerPosition(const chess::Position &pos, bool preselect);

    GameSetup setup() const;
    // Which side the board should face: the human's color, or White.
    chess::Color viewerColor() const { return viewer_; }

    void accept() override;

private:
    void updateEnabled();
    void loadSettings();
    void saveSettings() const;
    GameController::Mode mode() const;

    QList<EngineConfig> engines_;
    QRadioButton *hvh_, *hve_, *eve_;
    QComboBox *humanColor_;
    QLabel *humanColorLabel_, *engine1Label_, *engine2Label_;
    QComboBox *engine1_, *engine2_;
    QRadioButton *tcNone_, *tcMoveTime_, *tcClock_;
    QDoubleSpinBox *moveTime_, *clockMinutes_, *clockIncrement_;
    QCheckBox *anarchy_;
    class QGroupBox *startBox_, *playersBox_;
    QComboBox *start_;
    chess::Position shown_;
    QLabel *hint_;
    chess::Color viewer_ = chess::White;
    mutable chess::Color randomColor_ = chess::White;
};
