// Game -> New match: two engines, the number of games, a time control and an
// optional opening file (EPD). Remembers the last choices.
#pragma once

#include "game/match.h"

#include <QDialog>

class QComboBox;
class QSpinBox;
class QLineEdit;
class QLabel;
class QCheckBox;

class MatchDialog : public QDialog {
    Q_OBJECT
public:
    MatchDialog(const QList<EngineConfig> &engines, QWidget *parent = nullptr);

    MatchSetup setup() const { return setup_; }
    void accept() override;

    // For tests: fill in the fields as a user would.
    void setValues(int engineA, int engineB, int games, const QString &timeControl, const QString &openings);

private:
    void checkOpenings();

    QList<EngineConfig> engines_;
    QComboBox *engineA_, *engineB_;
    QSpinBox *games_;
    QLineEdit *timeControl_, *openings_;
    QLabel *openingsInfo_, *error_;
    QCheckBox *anarchy_;
    MatchSetup setup_;
};
