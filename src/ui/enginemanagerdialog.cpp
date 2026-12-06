#include "ui/enginemanagerdialog.h"
#include "ui/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

QLabel *heading(const QString &text)
{
    auto *l = new QLabel(text.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}

// String options that name a file or folder get a browse button.
bool looksLikePath(const QString &optionName)
{
    static const QStringList hints = {"path", "file", "book", "dir", "folder", "net", "eval"};
    const QString n = optionName.toLower();
    for (const QString &h : hints)
        if (n.contains(h))
            return true;
    return false;
}

QString quoteArgs(const QStringList &args)
{
    QStringList out;
    for (QString a : args)
        out << (a.contains(' ') ? '"' + a + '"' : a);
    return out.join(' ');
}

} // namespace

EngineManagerDialog::EngineManagerDialog(const QList<EngineConfig> &engines, QWidget *parent)
    : QDialog(parent), engines_(engines)
{
    setWindowTitle("Manage engines");
    resize(900, 640);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 12);
    auto *columns = new QHBoxLayout;
    root->addLayout(columns, 1);

    // Left: the engine list.
    auto *left = new QVBoxLayout;
    left->addWidget(heading("Engines"));
    list_ = new QListWidget;
    list_->setMinimumWidth(200);
    for (const EngineConfig &e : engines_)
        list_->addItem(e.name);
    left->addWidget(list_, 1);
    auto *listButtons = new QHBoxLayout;
    auto *addButton = new QPushButton("Add…");
    addButton->setToolTip("Choose an engine executable");
    removeButton_ = new QPushButton("Remove");
    listButtons->addWidget(addButton);
    listButtons->addWidget(removeButton_);
    left->addLayout(listButtons);
    columns->addLayout(left);
    columns->addSpacing(12);

    // Right: the selected engine.
    auto *right = new QVBoxLayout;
    right->addWidget(heading("Engine"));
    auto *general = new QFormLayout;
    name_ = new QLineEdit;
    command_ = new QLineEdit;
    command_->setPlaceholderText("/path/to/engine");
    arguments_ = new QLineEdit;
    arguments_->setPlaceholderText("none");
    workingDir_ = new QLineEdit;
    workingDir_->setPlaceholderText("the executable's own folder");
    auto withBrowse = [this](QLineEdit *edit, auto slot) {
        auto *h = new QHBoxLayout;
        h->addWidget(edit, 1);
        auto *b = new QPushButton("Browse…");
        connect(b, &QPushButton::clicked, this, slot);
        h->addWidget(b);
        return h;
    };
    general->addRow("Name", name_);
    general->addRow("Executable", withBrowse(command_, &EngineManagerDialog::browseCommand));
    general->addRow("Arguments", arguments_);
    general->addRow("Working folder", withBrowse(workingDir_, &EngineManagerDialog::browseWorkingDirectory));
    right->addLayout(general);

    right->addSpacing(8);
    auto *optionHeader = new QHBoxLayout;
    optionHeader->addWidget(heading("UCI options"));
    optionHeader->addStretch(1);
    resetButton_ = new QPushButton("Reset to defaults");
    resetButton_->setToolTip("Set every option back to the engine's own default");
    optionHeader->addWidget(resetButton_);
    right->addLayout(optionHeader);
    optionStatus_ = new QLabel;
    optionStatus_->setWordWrap(true);
    right->addWidget(optionStatus_);

    optionPanel_ = new QWidget;
    optionForm_ = new QFormLayout(optionPanel_);
    optionForm_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *scroll = new QScrollArea;
    scroll->setWidget(optionPanel_);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    right->addWidget(scroll, 1);
    auto *legend = new QLabel(QStringLiteral("Options in <b style='color:%1'>bold cyan</b> differ from the "
                                             "engine's default and are saved; the rest are left to the engine.")
                                  .arg(theme::Cyan.name()));
    legend->setStyleSheet("color: #a8a8a8;");
    legend->setWordWrap(true);
    right->addWidget(legend);
    columns->addLayout(right, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    connect(list_, &QListWidget::currentRowChanged, this, &EngineManagerDialog::onSelectionChanged);
    connect(addButton, &QPushButton::clicked, this, [this] {
        QString path = QFileDialog::getOpenFileName(this, "Choose an engine executable", QDir::homePath());
        if (!path.isEmpty())
            addEngine(path);
    });
    connect(removeButton_, &QPushButton::clicked, this, &EngineManagerDialog::removeCurrent);
    connect(resetButton_, &QPushButton::clicked, this, &EngineManagerDialog::resetOptions);
    connect(name_, &QLineEdit::textEdited, this, [this](const QString &t) {
        nameFromEngine_ = false;  // the user chose a name: keep it
        if (QListWidgetItem *it = list_->item(current_))
            it->setText(t);
    });
    connect(command_, &QLineEdit::editingFinished, this, [this] {
        if (current_ >= 0 && command_->text() != probedCommand_) {
            storeForm();
            startProbe();
        }
    });

    if (!engines_.isEmpty())
        list_->setCurrentRow(0);
    else
        onSelectionChanged(-1);
}

EngineManagerDialog::~EngineManagerDialog()
{
    stopProbe();
}

void EngineManagerDialog::selectEngine(int index)
{
    list_->setCurrentRow(index);
}

void EngineManagerDialog::onSelectionChanged(int row)
{
    storeForm();
    stopProbe();
    current_ = row;
    nameFromEngine_ = false;
    const bool has = row >= 0 && row < engines_.size();
    for (QWidget *w : {static_cast<QWidget *>(name_), static_cast<QWidget *>(command_),
                       static_cast<QWidget *>(arguments_), static_cast<QWidget *>(workingDir_),
                       static_cast<QWidget *>(removeButton_), static_cast<QWidget *>(resetButton_)})
        w->setEnabled(has);
    loadForm();
    if (has)
        startProbe();
}

void EngineManagerDialog::loadForm()
{
    rows_.clear();
    if (current_ < 0 || current_ >= engines_.size()) {
        for (QLineEdit *e : {name_, command_, arguments_, workingDir_})
            e->clear();
        clearOptionForm("Add an engine with “Add…”.");
        return;
    }
    const EngineConfig &e = engines_[current_];
    name_->setText(e.name);
    command_->setText(e.command);
    arguments_->setText(quoteArgs(e.arguments));
    workingDir_->setText(e.workingDirectory);
    clearOptionForm("Reading options…");
}

void EngineManagerDialog::storeForm()
{
    if (current_ < 0 || current_ >= engines_.size())
        return;
    EngineConfig &e = engines_[current_];
    e.name = name_->text().trimmed();
    e.command = command_->text().trimmed();
    e.arguments = QProcess::splitCommand(arguments_->text());
    e.workingDirectory = workingDir_->text().trimmed();
    // Only a successfully read form may rewrite the options; otherwise keep what was saved.
    if (rows_.isEmpty() || probedCommand_ != e.command)
        return;
    e.options.clear();
    for (const OptionRow &r : rows_) {
        const QString v = optionValue(r);
        if (r.option.type == UciOption::Type::Button) {
            if (!v.isNull())
                e.options.insert(r.option.name, QString());
        } else if (v != r.option.defaultValue) {
            e.options.insert(r.option.name, v);
        }
    }
}

void EngineManagerDialog::startProbe()
{
    stopProbe();
    rows_.clear();
    if (current_ < 0)
        return;
    EngineConfig cfg = engines_[current_];
    probedCommand_ = cfg.command;
    if (cfg.command.isEmpty()) {
        clearOptionForm("Choose the engine's executable.");
        return;
    }
    QFileInfo fi(cfg.command);
    if (!fi.isFile() || !fi.isExecutable()) {
        clearOptionForm("Not an executable file: " + cfg.command, true);
        return;
    }
    clearOptionForm("Reading options…");
    // Probe with the engine's own defaults: a bad saved value must not stop us reading the list.
    cfg.options.clear();
    probe_ = new UciEngine(cfg, this);
    connect(probe_, &UciEngine::ready, this, [this] {
        const QList<UciOption> options = probe_->options();
        const QString id = probe_->idName();
        stopProbe();
        if (nameFromEngine_ && !id.isEmpty()) {
            const QString n = uniqueName(id, current_);
            name_->setText(n);
            engines_[current_].name = n;
            list_->item(current_)->setText(n);
        }
        buildOptionForm(options);
    });
    connect(probe_, &UciEngine::failed, this, [this](const QString &reason) {
        stopProbe();
        clearOptionForm("Could not read the options: " + reason, true);
    });
    probe_->start();
}

void EngineManagerDialog::stopProbe()
{
    if (!probe_)
        return;
    probe_->disconnect(this);
    probe_->quit();
    probe_->deleteLater();
    probe_ = nullptr;
}

void EngineManagerDialog::clearOptionForm(const QString &message, bool error)
{
    while (optionForm_->rowCount() > 0)
        optionForm_->removeRow(0);
    rows_.clear();
    optionStatus_->setText(message);
    optionStatus_->setStyleSheet(error ? QStringLiteral("color: %1; font-weight: 600;").arg(theme::Red.name())
                                       : QStringLiteral("color: #a8a8a8;"));
    optionStatus_->setVisible(!message.isEmpty());
}

void EngineManagerDialog::buildOptionForm(const QList<UciOption> &options)
{
    clearOptionForm(options.isEmpty() ? QStringLiteral("This engine has no options.") : QString());
    const QMap<QString, QString> saved = engines_[current_].options;
    for (const UciOption &o : options) {
        OptionRow row;
        row.option = o;
        row.label = new QLabel(o.name);
        // Reserve the bold width up front: changed options turn bold, and the form
        // column does not grow afterwards.
        QFont bold = row.label->font();
        bold.setBold(true);
        row.label->setMinimumWidth(QFontMetrics(bold).horizontalAdvance(o.name) + 6);
        const QString value = saved.value(o.name, o.defaultValue);
        const int index = rows_.size();
        auto changed = [this, index] { markChanged(rows_[index]); };

        switch (o.type) {
        case UciOption::Type::Spin: {
            auto *s = new QSpinBox;
            s->setRange(o.min, qMax(o.min, o.max));
            s->setValue(value.toInt());
            s->setToolTip(QStringLiteral("%1 to %2, default %3").arg(o.min).arg(o.max).arg(o.defaultValue));
            connect(s, &QSpinBox::valueChanged, this, changed);
            row.editor = s;
            break;
        }
        case UciOption::Type::Check: {
            auto *c = new QCheckBox;
            c->setChecked(value == "true");
            c->setToolTip("Default: " + o.defaultValue);
            connect(c, &QCheckBox::toggled, this, changed);
            row.editor = c;
            break;
        }
        case UciOption::Type::Combo: {
            auto *c = new QComboBox;
            c->addItems(o.vars);
            c->setCurrentText(value);
            c->setToolTip("Default: " + o.defaultValue);
            connect(c, &QComboBox::currentTextChanged, this, changed);
            row.editor = c;
            break;
        }
        case UciOption::Type::Button: {
            // A button has no value; it can be pressed every time the engine starts.
            auto *c = new QCheckBox("Press when the engine starts");
            c->setChecked(saved.contains(o.name));
            connect(c, &QCheckBox::toggled, this, changed);
            row.editor = c;
            break;
        }
        case UciOption::Type::String: {
            auto *e = new QLineEdit(value);
            e->setPlaceholderText(o.defaultValue.isEmpty() ? QStringLiteral("(empty)") : o.defaultValue);
            connect(e, &QLineEdit::textChanged, this, changed);
            row.editor = e;
            if (looksLikePath(o.name)) {
                auto *box = new QWidget;
                auto *h = new QHBoxLayout(box);
                h->setContentsMargins(0, 0, 0, 0);
                h->addWidget(e, 1);
                auto *b = new QPushButton("…");
                b->setToolTip("Choose a file");
                connect(b, &QPushButton::clicked, this, [this, e] {
                    QString p = QFileDialog::getOpenFileName(this, "Choose a file", e->text());
                    if (!p.isEmpty())
                        e->setText(p);
                });
                h->addWidget(b);
                optionForm_->addRow(row.label, box);
                rows_ << row;
                markChanged(rows_.last());
                continue;
            }
            break;
        }
        }
        optionForm_->addRow(row.label, row.editor);
        rows_ << row;
        markChanged(rows_.last());
    }
}

QString EngineManagerDialog::optionValue(const OptionRow &row) const
{
    switch (row.option.type) {
    case UciOption::Type::Spin:
        return QString::number(static_cast<QSpinBox *>(row.editor)->value());
    case UciOption::Type::Check:
        return static_cast<QCheckBox *>(row.editor)->isChecked() ? "true" : "false";
    case UciOption::Type::Combo:
        return static_cast<QComboBox *>(row.editor)->currentText();
    case UciOption::Type::String:
        return static_cast<QLineEdit *>(row.editor)->text();
    case UciOption::Type::Button:
        // Null = not pressed at start; empty = pressed.
        return static_cast<QCheckBox *>(row.editor)->isChecked() ? QStringLiteral("") : QString();
    }
    return {};
}

void EngineManagerDialog::markChanged(const OptionRow &row)
{
    const QString v = optionValue(row);
    const bool changed = row.option.type == UciOption::Type::Button ? !v.isNull() : v != row.option.defaultValue;
    row.label->setStyleSheet(changed ? QStringLiteral("color: %1; font-weight: 700;").arg(theme::Cyan.name())
                                     : QString());
    row.label->setToolTip(changed ? "Changed from the default (" + row.option.defaultValue + "): saved"
                                  : QStringLiteral("Engine default"));
}

void EngineManagerDialog::resetOptions()
{
    for (const OptionRow &r : std::as_const(rows_)) {
        const QString d = r.option.defaultValue;
        switch (r.option.type) {
        case UciOption::Type::Spin: static_cast<QSpinBox *>(r.editor)->setValue(d.toInt()); break;
        case UciOption::Type::Check: static_cast<QCheckBox *>(r.editor)->setChecked(d == "true"); break;
        case UciOption::Type::Combo: static_cast<QComboBox *>(r.editor)->setCurrentText(d); break;
        case UciOption::Type::String: static_cast<QLineEdit *>(r.editor)->setText(d); break;
        case UciOption::Type::Button: static_cast<QCheckBox *>(r.editor)->setChecked(false); break;
        }
    }
}

void EngineManagerDialog::addEngine(const QString &executable)
{
    storeForm();
    EngineConfig e;
    e.command = executable;
    e.name = uniqueName(QFileInfo(executable).completeBaseName());
    engines_ << e;
    list_->addItem(e.name);
    list_->setCurrentRow(engines_.size() - 1);  // loads the form and starts the probe
    nameFromEngine_ = true;  // set after the selection change, which resets it
}

void EngineManagerDialog::removeCurrent()
{
    if (current_ < 0)
        return;
    stopProbe();
    rows_.clear();  // so storeForm() does not write into the next engine
    const int index = current_;
    current_ = -1;
    engines_.removeAt(index);
    delete list_->takeItem(index);
    list_->setCurrentRow(qMin(index, engines_.size() - 1));
    if (engines_.isEmpty())
        onSelectionChanged(-1);
}

void EngineManagerDialog::browseCommand()
{
    QString start = command_->text().isEmpty() ? QDir::homePath() : QFileInfo(command_->text()).absolutePath();
    QString path = QFileDialog::getOpenFileName(this, "Choose the engine executable", start);
    if (path.isEmpty())
        return;
    command_->setText(path);
    storeForm();
    startProbe();
}

void EngineManagerDialog::browseWorkingDirectory()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Working folder", workingDir_->text());
    if (!dir.isEmpty())
        workingDir_->setText(dir);
}

QString EngineManagerDialog::uniqueName(const QString &wanted, int ignoreIndex) const
{
    QString base = wanted.trimmed().isEmpty() ? QStringLiteral("Engine") : wanted.trimmed();
    QString name = base;
    for (int n = 2;; ++n) {
        bool taken = false;
        for (int i = 0; i < engines_.size(); ++i)
            taken |= i != ignoreIndex && engines_[i].name == name;
        if (!taken)
            return name;
        name = QStringLiteral("%1 (%2)").arg(base).arg(n);
    }
}

void EngineManagerDialog::accept()
{
    storeForm();
    for (int i = 0; i < engines_.size(); ++i) {
        const EngineConfig &e = engines_[i];
        QString problem;
        if (e.name.isEmpty())
            problem = "Every engine needs a name.";
        else if (uniqueName(e.name, i) != e.name)
            problem = QStringLiteral("There are two engines called “%1”.").arg(e.name);
        else if (e.command.isEmpty())
            problem = QStringLiteral("“%1” has no executable.").arg(e.name);
        if (!problem.isEmpty()) {
            list_->setCurrentRow(i);
            QMessageBox::warning(this, "Manage engines", problem);
            return;
        }
    }
    stopProbe();
    QDialog::accept();
}
