#include "ui/mainwindow.h"
#include "ui/theme.h"

#include <QApplication>
#include <QIcon>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("VerXgine");
    QApplication::setApplicationVersion(PROJECT_VERSION);
    QApplication::setOrganizationName("verxgine");
    // Wayland compositors match the window to a .desktop file by this name.
    QGuiApplication::setDesktopFileName("verxgine");
    QApplication::setWindowIcon(QIcon(":/verxgine_logo.png"));

    theme::apply(app);

    MainWindow window;
    window.show();

    // Developer aid: "--screenshot out.png" renders the window once and exits,
    // so the look can be checked without a display (QT_QPA_PLATFORM=offscreen).
    const QStringList args = app.arguments();
    int shot = args.indexOf("--screenshot");
    if (shot > 0 && shot + 1 < args.size()) {
        QTimer::singleShot(300, &app, [&] {
            window.grab().save(args.at(shot + 1));
            app.quit();
        });
    }
    return app.exec();
}
