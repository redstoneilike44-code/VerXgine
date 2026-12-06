// "Engine debug" panel: raw UCI traffic, GUI -> engine in cyan, engine -> GUI in
// white, stderr in orange, problems in red. Lines are buffered and drawn in
// batches, so fast engine games cannot flood the event loop.
#pragma once

#include "chess/types.h"

#include <QStringList>
#include <QWidget>

class QCheckBox;
class QPlainTextEdit;
class QTimer;

class EngineDebugWidget : public QWidget {
    Q_OBJECT
public:
    explicit EngineDebugWidget(QWidget *parent = nullptr);

    void addLine(chess::Color side, const QString &engine, bool sent, const QString &line);
    void addMessage(const QString &text);
    void clear();

    QString plainText();  // everything shown (flushes first), for tests and copying

private:
    void flush();

    QPlainTextEdit *view_;
    QCheckBox *hideInfo_;
    QCheckBox *follow_;
    QTimer *flushTimer_;
    QStringList pending_;  // HTML lines waiting for the next flush
};
