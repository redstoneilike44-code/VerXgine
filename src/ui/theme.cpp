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
    )"));
}

} // namespace theme
