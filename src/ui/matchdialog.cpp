#include "ui/matchdialog.h"
#include "ui/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

MatchDialog::MatchDialog(const QList<EngineConfig> &engines, QWidget *parent) : QDialog(parent), engines_(engines)
{
    setWindowTitle("New match");
    auto *v = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    engineA_ = new QComboBox;
    engineB_ = new QComboBox;
    for (const EngineConfig &e : engines) {
        engineA_->addItem(e.name);
        engineB_->addItem(e.name);
    }
    games_ = new QSpinBox;
    games_->setRange(1, 10000);
    games_->setToolTip("An even number gives every opening to both engines once as White");
    timeControl_ = new QLineEdit;
    timeControl_->setPlaceholderText("1+0.1  (minutes + seconds)   or   1s/move");
    timeControl_->setToolTip("\"1+0.1\": 1 minute each plus 0.1 s per move; \"0.5s/move\": a fixed time per move");
    openings_ = new QLineEdit;
    openings_->setPlaceholderText("none: every game from the start position");
    auto *browse = new QPushButton("Choose...");
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString start = openings_->text().isEmpty() ? QDir::homePath() : QFileInfo(openings_->text()).path();
        const QString path = QFileDialog::getOpenFileName(this, "Opening positions", start,
                                                          "Positions (*.epd *.fen *.txt);;All files (*)");
        if (!path.isEmpty())
            openings_->setText(path);
    });
    auto *openingsRow = new QHBoxLayout;
    openingsRow->addWidget(openings_, 1);
    openingsRow->addWidget(browse);
    openingsInfo_ = new QLabel;
    openingsInfo_->setStyleSheet("color: #a8a8a8;");
    connect(openings_, &QLineEdit::textChanged, this, &MatchDialog::checkOpenings);
    anarchy_ = new QCheckBox("Anarchy (illegal moves allowed)");

    form->addRow("Engine A", engineA_);
    form->addRow("Engine B", engineB_);
    form->addRow("Games", games_);
    form->addRow("Time control", timeControl_);
    form->addRow("Openings (EPD)", openingsRow);
    form->addRow("", openingsInfo_);
    form->addRow("", anarchy_);
    v->addLayout(form);
    auto *note = new QLabel("Colors alternate every game. With an opening file, each opening is played "
                            "twice: once with each engine as White.");
    note->setWordWrap(true);
    note->setStyleSheet("color: #a8a8a8;");
    v->addWidget(note);
    error_ = new QLabel;
    error_->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(theme::Red.name()));
    error_->hide();
    v->addWidget(error_);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Start match");
    connect(buttons, &QDialogButtonBox::accepted, this, &MatchDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(buttons);

    // The last match's choices.
    QSettings st;
    engineA_->setCurrentIndex(qMax(0, engineA_->findText(st.value("match/engineA").toString())));
    const int b = engineB_->findText(st.value("match/engineB").toString());
    engineB_->setCurrentIndex(b >= 0 ? b : qMin(1, engineB_->count() - 1));
    games_->setValue(st.value("match/games", 10).toInt());
    timeControl_->setText(st.value("match/timeControl", "1+0.1").toString());
    openings_->setText(st.value("match/openings").toString());
    anarchy_->setChecked(st.value("match/anarchy", false).toBool());
    checkOpenings();
    setMinimumWidth(520);
}

void MatchDialog::setValues(int engineA, int engineB, int games, const QString &timeControl, const QString &openings)
{
    engineA_->setCurrentIndex(engineA);
    engineB_->setCurrentIndex(engineB);
    games_->setValue(games);
    timeControl_->setText(timeControl);
    openings_->setText(openings);
}

void MatchDialog::checkOpenings()
{
    const QString path = openings_->text().trimmed();
    if (path.isEmpty()) {
        openingsInfo_->setText("Every game starts from the standard position.");
        return;
    }
    std::vector<chess::Position> positions;
    QString error;
    int skipped = 0;
    if (!Match::readOpenings(path, positions, &error, &skipped))
        openingsInfo_->setText(error);
    else
        openingsInfo_->setText(QStringLiteral("%1 positions%2").arg(positions.size())
                                   .arg(skipped ? QStringLiteral(" (%1 lines skipped)").arg(skipped) : QString()));
}

void MatchDialog::accept()
{
    auto fail = [this](const QString &text) {
        error_->setText(text);
        error_->show();
    };
    if (engines_.isEmpty())
        return fail("No engines yet: add them in Engines -> Manage engines.");
    MatchSetup s;
    s.engines[0] = engines_[engineA_->currentIndex()];
    s.engines[1] = engines_[engineB_->currentIndex()];
    s.games = games_->value();
    if (!TimeControl::parse(timeControl_->text().trimmed(), s.timeControl) || s.timeControl.type == TimeControl::Type::None)
        return fail("Time control: write it like \"1+0.1\" (minutes + seconds) or \"1s/move\".");
    s.openingsFile = openings_->text().trimmed();
    if (!s.openingsFile.isEmpty()) {
        QString error;
        if (!Match::readOpenings(s.openingsFile, s.openings, &error))
            return fail("Openings: " + error);
    }
    s.anarchy = anarchy_->isChecked();
    setup_ = s;
    QSettings st;
    st.setValue("match/engineA", engineA_->currentText());
    st.setValue("match/engineB", engineB_->currentText());
    st.setValue("match/games", s.games);
    st.setValue("match/timeControl", timeControl_->text().trimmed());
    st.setValue("match/openings", s.openingsFile);
    st.setValue("match/anarchy", s.anarchy);
    QDialog::accept();
}
