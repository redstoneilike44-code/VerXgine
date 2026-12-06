// Vertical evaluation bar next to the board: the white part grows when White is better.
#pragma once

#include "chess/types.h"
#include "uci/uciengine.h"

#include <QWidget>

#include <optional>

// An engine score from White's point of view.
struct Evaluation {
    bool mate = false;
    int value = 0;  // centipawns, or moves to mate (positive = White mates)

    // `mover` is the side the engine searched for (UCI scores are from its view).
    static std::optional<Evaluation> fromInfo(const SearchInfo &info, chess::Color mover);
    QString text() const;     // "+0.35", "-1.20", "M5", "-M3"
    double whiteShare() const; // 0..1: how much of the bar is white
};

class EvalBar : public QWidget {
    Q_OBJECT
public:
    explicit EvalBar(QWidget *parent = nullptr);

    void setEvaluation(const std::optional<Evaluation> &e);
    void setFlipped(bool flipped);  // White at the top when the board is flipped

    QSize sizeHint() const override { return {34, 400}; }
    QSize minimumSizeHint() const override { return {34, 100}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    std::optional<Evaluation> eval_;
    bool flipped_ = false;
};
