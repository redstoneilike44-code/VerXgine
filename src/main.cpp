#include "audio/soundplayer.h"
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

    // "--export-sounds DIR" writes the built-in sounds as .wav files and exits:
    // a starting point for making your own (see View -> Sound).
    const QStringList args = app.arguments();
    if (int i = args.indexOf("--export-sounds"); i > 0 && i + 1 < args.size()) {
        QString error;
        if (!SoundPlayer::exportBuiltIn(args.at(i + 1), &error)) {
            qCritical("Could not export the sounds: %s", qPrintable(error));
            return 1;
        }
        return 0;
    }

    MainWindow window;
    window.show();

    // Developer aid: "--screenshot out.png" renders the window once and exits,
    // so the look can be checked without a display (QT_QPA_PLATFORM=offscreen).
    int shot = args.indexOf("--screenshot");
    if (shot > 0 && shot + 1 < args.size()) {
        QTimer::singleShot(300, &app, [&] {
            window.grab().save(args.at(shot + 1));
            app.quit();
        });
    }
    return app.exec();
}
