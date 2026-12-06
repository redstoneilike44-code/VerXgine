#include "ui/theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>

namespace theme {

void apply(QApplication &app)
{
    // Fusion respects the palette fully; native styles may ignore parts of a dark palette.
    app.setStyle(QStyleFactory::create("Fusion"));

    QPalette p;
    p.setColor(QPalette::Window, Background);
    p.setColor(QPalette::WindowText, Text);
    p.setColor(QPalette::Base, Panel);
    p.setColor(QPalette::AlternateBase, QColor(0x24, 0x24, 0x24));
    p.setColor(QPalette::Text, Text);
    p.setColor(QPalette::Button, QColor(0x26, 0x26, 0x26));
    p.setColor(QPalette::ButtonText, Text);
    p.setColor(QPalette::ToolTipBase, Panel);
    p.setColor(QPalette::ToolTipText, Text);
    p.setColor(QPalette::PlaceholderText, TextDim);
    // Selection uses cyan with black text: readable for every kind of color vision.
    p.setColor(QPalette::Highlight, Cyan);
    p.setColor(QPalette::HighlightedText, Qt::black);
    p.setColor(QPalette::Link, Cyan);
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x77, 0x77, 0x77));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x77, 0x77, 0x77));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x77, 0x77, 0x77));
    app.setPalette(p);

    QFont f = app.font();
    f.setFamilies({"Inter", "Noto Sans", "DejaVu Sans", "sans-serif"});
    f.setPointSize(10);
    app.setFont(f);

    app.setStyleSheet(QStringLiteral(R"(
        QMainWindow, QDialog { background: #121212; }
        QMenuBar { background: #121212; color: #ececec; border-bottom: 1px solid #262626; }
        QMenuBar::item:selected { background: #2a2a2a; }
        QMenu { background: #1c1c1c; color: #ececec; border: 1px solid #333; }
        QMenu::item:selected { background: #00e5ff; color: #000; }
        QMenu::item:disabled { color: #666; }
        QMenu::icon:checked { background: #3a3a3a; border: 2px solid #00e5ff; border-radius: 3px; }
        QDockWidget { color: #a8a8a8; }
        QDockWidget::title { background: #1c1c1c; padding: 4px 8px; }
        QSplitter::handle { background: #121212; }
        QListWidget, QPlainTextEdit, QTextEdit, QTableWidget {
            background: #1c1c1c; border: 1px solid #333; border-radius: 4px; }
        QLabel#sectionTitle { color: #a8a8a8; font-weight: 600; letter-spacing: 1px; }
        QPushButton { background: #262626; border: 1px solid #444; border-radius: 4px; padding: 5px 12px; }
        QPushButton:hover { border-color: #00e5ff; }
        QPushButton:pressed { background: #333; }
        QToolTip { border: 1px solid #444; }
        /* Fusion draws radio buttons and checkboxes dark-on-dark: make them bright. */
        QRadioButton::indicator, QCheckBox::indicator {
            width: 14px; height: 14px; border: 2px solid #c8c8c8; background: #121212; }
        QRadioButton::indicator { border-radius: 9px; }
        QCheckBox::indicator { border-radius: 3px; }
        QRadioButton::indicator:hover, QCheckBox::indicator:hover { border-color: #00e5ff; }
        QRadioButton::indicator:checked {
            border-color: #00e5ff;
            background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5,
                stop:0 #00e5ff, stop:0.5 #00e5ff, stop:0.56 #121212, stop:1 #121212); }
        QCheckBox::indicator:checked { border-color: #00e5ff; background: #00e5ff; }
        QRadioButton::indicator:disabled, QCheckBox::indicator:disabled { border-color: #555; }
        QRadioButton:disabled, QCheckBox:disabled { color: #777; }
        QGroupBox { font-weight: 600; color: #a8a8a8; }
        QComboBox, QDoubleSpinBox, QSpinBox, QLineEdit {
            background: #1c1c1c; border: 1px solid #555; border-radius: 4px; padding: 3px 6px; }
        QComboBox:focus, QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus { border-color: #00e5ff; }
        QComboBox:disabled, QDoubleSpinBox:disabled, QSpinBox:disabled, QLineEdit:disabled { color: #777; border-color: #333; }
        QComboBox::drop-down { border: none; width: 20px; }
        QComboBox::down-arrow { image: url(:/resources/ui/arrow-down.svg); width: 10px; height: 10px; }
        QComboBox QAbstractItemView { background: #1c1c1c; border: 1px solid #555;
            selection-background-color: #00e5ff; selection-color: #000; }
        QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { border: none; width: 18px; }
        QAbstractSpinBox::up-arrow { image: url(:/resources/ui/arrow-up.svg); width: 9px; height: 9px; }
        QAbstractSpinBox::down-arrow { image: url(:/resources/ui/arrow-down.svg); width: 9px; height: 9px; }
        QComboBox::down-arrow:disabled, QAbstractSpinBox::up-arrow:disabled,
        QAbstractSpinBox::down-arrow:disabled { image: none; }
        QStatusBar { color: #ff9f1a; }
    )"));
}

} // namespace theme
