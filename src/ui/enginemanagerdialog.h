// Engines -> Manage engines: add, remove and configure UCI engines.
// The option form is generated from what the engine itself reports: when an
// engine is selected it is started briefly ("probed") to read its options.
#pragma once

#include "uci/engineconfig.h"
#include "uci/uciengine.h"

#include <QDialog>
#include <QList>

class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;

class EngineManagerDialog : public QDialog {
    Q_OBJECT
public:
    EngineManagerDialog(const QList<EngineConfig> &engines, QWidget *parent = nullptr);
    ~EngineManagerDialog() override;

    // The edited list; valid after the dialog was accepted.
    QList<EngineConfig> engines() const { return engines_; }

    // Adds an engine by its executable (what "Add..." does after its file dialog).
    void addEngine(const QString &executable);
    void selectEngine(int index);
    bool isProbing() const { return probe_ != nullptr; }

    void accept() override;

private:
    struct OptionRow {
        UciOption option;
        QLabel *label = nullptr;
        QWidget *editor = nullptr;
    };

    void onSelectionChanged(int row);
    void storeForm();       // form -> engines_[current_]
    void loadForm();        // engines_[current_] -> form
    void startProbe();
    void stopProbe();
    void buildOptionForm(const QList<UciOption> &options);
    void clearOptionForm(const QString &message, bool error = false);
    QString optionValue(const OptionRow &row) const;  // current value, as UCI text
    void markChanged(const OptionRow &row);
    void resetOptions();
    void removeCurrent();
    void browseCommand();
    void browseWorkingDirectory();
    QString uniqueName(const QString &wanted, int ignoreIndex = -1) const;

    QList<EngineConfig> engines_;
    int current_ = -1;

    QListWidget *list_;
    QLineEdit *name_, *command_, *arguments_, *workingDir_;
    QPushButton *removeButton_, *resetButton_;
    QLabel *optionStatus_;
    QWidget *optionPanel_;
    QFormLayout *optionForm_;
    QList<OptionRow> rows_;

    UciEngine *probe_ = nullptr;
    QString probedCommand_;  // the form shows options of this executable
    bool nameFromEngine_ = false;  // rename a fresh engine after its "id name"
};
