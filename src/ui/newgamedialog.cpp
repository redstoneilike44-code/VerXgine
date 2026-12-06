#include "ui/newgamedialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QVBoxLayout>

using namespace chess;

NewGameDialog::NewGameDialog(const QList<EngineConfig> &engines, QWidget *parent)
    : QDialog(parent), engines_(engines)
{
    setWindowTitle("New game");
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(20, 20, 20, 16);
    v->setSpacing(12);

    // Mode.
    auto *modeBox = new QGroupBox("Mode");
    auto *modeLayout = new QVBoxLayout(modeBox);
    hvh_ = new QRadioButton("You vs You  (two players, one board)");
    hve_ = new QRadioButton("You vs Engine");
    eve_ = new QRadioButton("Engine vs Engine  (you watch)");
    auto *modes = new QButtonGroup(this);
    for (QRadioButton *b : {hvh_, hve_, eve_}) {
        modes->addButton(b);
        modeLayout->addWidget(b);
    }
    v->addWidget(modeBox);

    // Players.
    playersBox_ = new QGroupBox("Players");
    auto *form = new QFormLayout(playersBox_);
    humanColor_ = new QComboBox;
    humanColor_->addItems({"White", "Black", "Random"});
    humanColorLabel_ = new QLabel("You play");
    form->addRow(humanColorLabel_, humanColor_);
    engine1_ = new QComboBox;
    engine2_ = new QComboBox;
    for (const EngineConfig &e : engines_) {
        engine1_->addItem(e.name);
        engine2_->addItem(e.name);
    }
    engine1Label_ = new QLabel("Engine");
    engine2Label_ = new QLabel("Black engine");
    form->addRow(engine1Label_, engine1_);
    form->addRow(engine2Label_, engine2_);
    v->addWidget(playersBox_);

    // Start position: only shown when the board holds something else.
    startBox_ = new QGroupBox("Start from");
    auto *startLayout = new QVBoxLayout(startBox_);
    start_ = new QComboBox;
    start_->addItems({"Standard start position", "The position on the board"});
    startLayout->addWidget(start_);
    startBox_->setVisible(false);
    v->addWidget(startBox_);

    // Time control.
    auto *tcBox = new QGroupBox("Time control");
    auto *tcLayout = new QVBoxLayout(tcBox);
    tcNone_ = new QRadioButton("No clock");
    tcMoveTime_ = new QRadioButton("Fixed time per move");
    tcClock_ = new QRadioButton("Clock with increment");
    auto *tcs = new QButtonGroup(this);
    moveTime_ = new QDoubleSpinBox;
    moveTime_->setRange(0.01, 3600);
    moveTime_->setDecimals(2);
    moveTime_->setSuffix(" s per move");
    clockMinutes_ = new QDoubleSpinBox;
    clockMinutes_->setRange(0.05, 600);
    clockMinutes_->setDecimals(2);
    clockMinutes_->setSuffix(" min");
    clockIncrement_ = new QDoubleSpinBox;
    clockIncrement_->setRange(0, 600);
    clockIncrement_->setDecimals(2);
    clockIncrement_->setSingleStep(0.5);
    clockIncrement_->setPrefix("+ ");
    clockIncrement_->setSuffix(" s");

    auto row = [&](QRadioButton *b, std::initializer_list<QWidget *> widgets) {
        tcs->addButton(b);
        auto *h = new QHBoxLayout;
        h->addWidget(b, 1);
        for (QWidget *w : widgets)
            h->addWidget(w);
        tcLayout->addLayout(h);
    };
    row(tcNone_, {});
    row(tcMoveTime_, {moveTime_});
    row(tcClock_, {clockMinutes_, clockIncrement_});
    v->addWidget(tcBox);

    anarchy_ = new QCheckBox("Anarchy mode: illegal moves are played, kings can be captured");
    anarchy_->setToolTip("Engines and humans may play any move. A hanging king is captured by the referee,\n"
                         "a side without a king loses, and a pawn on the first or last rank becomes a queen.");
    v->addWidget(anarchy_);

    hint_ = new QLabel;
    hint_->setWordWrap(true);
    hint_->setStyleSheet("color: #ff9f1a;");
    v->addWidget(hint_);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Start");
    connect(anarchy_, &QCheckBox::toggled, this, &NewGameDialog::updateEnabled);
    connect(start_, &QComboBox::currentIndexChanged, this, &NewGameDialog::updateEnabled);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(buttons);

    loadSettings();
    for (QRadioButton *b : {hvh_, hve_, eve_, tcNone_, tcMoveTime_, tcClock_})
        connect(b, &QRadioButton::toggled, this, &NewGameDialog::updateEnabled);
    updateEnabled();
}

GameController::Mode NewGameDialog::mode() const
{
    if (hve_->isChecked())
        return GameController::Mode::HumanVsEngine;
    if (eve_->isChecked())
        return GameController::Mode::EngineVsEngine;
    return GameController::Mode::HumanVsHuman;
}

void NewGameDialog::updateEnabled()
{
    const auto m = mode();
    const bool hve = m == GameController::Mode::HumanVsEngine;
    const bool eve = m == GameController::Mode::EngineVsEngine;
    const bool haveEngines = !engines_.isEmpty();

    playersBox_->setVisible(hve || eve);  // You vs You has nothing to choose
    humanColorLabel_->setVisible(hve);
    humanColor_->setVisible(hve);
    engine1Label_->setText(eve ? "White engine" : "Engine");
    engine1Label_->setVisible(hve || eve);
    engine1_->setVisible(hve || eve);
    engine2Label_->setVisible(eve);
    engine2_->setVisible(eve);

    // Engines always need a time limit.
    tcNone_->setEnabled(m == GameController::Mode::HumanVsHuman);
    if (!tcNone_->isEnabled() && tcNone_->isChecked())
        tcClock_->setChecked(true);
    moveTime_->setEnabled(tcMoveTime_->isChecked());
    clockMinutes_->setEnabled(tcClock_->isChecked());
    clockIncrement_->setEnabled(tcClock_->isChecked());

    QString hint;
    if ((hve || eve) && !haveEngines)
        hint = "No engines configured. Add one under Engines → Manage engines.";
    else if (start_->currentIndex() == 1 && !anarchy_->isChecked()
             && !shown_.problem().empty())
        hint = "This position is not legal chess (" + QString::fromStdString(shown_.problem())
               + "). Tick Anarchy mode to play it anyway.";
    hint_->setText(hint);
    hint_->setVisible(!hint_->text().isEmpty());
    adjustSize();
}

GameSetup NewGameDialog::setup() const
{
    GameSetup s;
    const auto m = mode();
    auto engineAt = [&](QComboBox *c) -> std::optional<EngineConfig> {
        int i = c->currentIndex();
        if (i < 0 || i >= engines_.size())
            return std::nullopt;
        return engines_[i];
    };
    if (m == GameController::Mode::HumanVsEngine) {
        Color human = humanColor_->currentIndex() == 1 ? Black
                      : humanColor_->currentIndex() == 2 ? randomColor_ : White;
        s.engines[opposite(human)] = engineAt(engine1_);
    } else if (m == GameController::Mode::EngineVsEngine) {
        s.engines[White] = engineAt(engine1_);
        s.engines[Black] = engineAt(engine2_);
    }
    if (tcMoveTime_->isChecked())
        s.timeControl = TimeControl::moveTime(qRound64(moveTime_->value() * 1000));
    else if (tcClock_->isChecked())
        s.timeControl = TimeControl::clock(qRound64(clockMinutes_->value() * 60000),
                                           qRound64(clockIncrement_->value() * 1000));
    s.anarchy = anarchy_->isChecked();
    if (start_->currentIndex() == 1)
        s.start = shown_;
    return s;
}

void NewGameDialog::offerPosition(const Position &pos, bool preselect)
{
    shown_ = pos;
    if (pos.fen() == Position::StartFen)
        return;
    startBox_->setVisible(true);
    start_->setItemText(1, "The position on the board  (" + QString::fromStdString(pos.fen()).section(' ', 0, 1) + ")");
    start_->setCurrentIndex(preselect ? 1 : 0);
    updateEnabled();
}

void NewGameDialog::accept()
{
    const auto m = mode();
    if (!hint_->text().isEmpty())
        return;  // the hint already says why
    // Pick the random color once, so setup() and viewerColor() agree.
    randomColor_ = QRandomGenerator::global()->bounded(2) ? Black : White;
    GameSetup s = setup();
    viewer_ = White;
    if (m == GameController::Mode::HumanVsEngine)
        viewer_ = s.isHuman(White) ? White : Black;
    saveSettings();
    QDialog::accept();
}

void NewGameDialog::loadSettings()
{
    QSettings st;
    st.beginGroup("newGame");
    QString m = st.value("mode", "hve").toString();
    (m == "hvh" ? hvh_ : m == "eve" && eve_->isEnabled() ? eve_ : hve_)->setChecked(true);
    humanColor_->setCurrentIndex(st.value("humanColor", 0).toInt());
    // Default opponent: VerXhess when it is installed.
    QString e1 = st.value("engine1", "VerXhess").toString(), e2 = st.value("engine2", "Stockfish").toString();
    if (int i = engine1_->findText(e1); i >= 0)
        engine1_->setCurrentIndex(i);
    if (int i = engine2_->findText(e2); i >= 0)
        engine2_->setCurrentIndex(i);
    QString tc = st.value("timeControl", "clock").toString();
    (tc == "none" ? tcNone_ : tc == "movetime" ? tcMoveTime_ : tcClock_)->setChecked(true);
    moveTime_->setValue(st.value("moveTime", 1.0).toDouble());
    clockMinutes_->setValue(st.value("clockMinutes", 5.0).toDouble());
    clockIncrement_->setValue(st.value("clockIncrement", 2.0).toDouble());
}

void NewGameDialog::saveSettings() const
{
    QSettings st;
    st.beginGroup("newGame");
    const auto m = mode();
    st.setValue("mode", m == GameController::Mode::HumanVsHuman    ? "hvh"
                        : m == GameController::Mode::EngineVsEngine ? "eve"
                                                                     : "hve");
    st.setValue("humanColor", humanColor_->currentIndex());
    st.setValue("engine1", engine1_->currentText());
    st.setValue("engine2", engine2_->currentText());
    st.setValue("timeControl", tcNone_->isChecked() ? "none" : tcMoveTime_->isChecked() ? "movetime" : "clock");
    st.setValue("moveTime", moveTime_->value());
    st.setValue("clockMinutes", clockMinutes_->value());
    st.setValue("clockIncrement", clockIncrement_->value());
}
