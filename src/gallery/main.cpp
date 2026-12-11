#include "gallerywindow.h"

#if defined(EMSCRIPTEN)
// Under Emscripten the style is embedded at link time (wasmstyle.cpp,
// docs/wasm.md): QStyleFactory cannot load the winui3 plugin in the browser.
QStyle *embeddedGalleryStyle();
#endif

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QFont>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("WinUI 3 Style Gallery"));
    application.setOrganizationName(QStringLiteral("WinUI3Style"));
#if defined(EMSCRIPTEN)
    QStyle *style = embeddedGalleryStyle();
#else
    QStyle *style = QStyleFactory::create(QStringLiteral("winui3"));
    if (!style) {
        qCritical() << "The winui3 QStyle plugin could not be loaded.";
        return 1;
    }
#endif
    application.setStyle(style);
    // Give the gallery app an icon from the style's own Fluent glyphs;
    // no bundled image or resource file is needed.
    application.setWindowIcon(style->standardIcon(QStyle::SP_DirHomeIcon));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("WinUI 3 Qt Widgets gallery"));
    parser.addHelpOption();
    QCommandLineOption captureOption(QStringLiteral("capture-dir"),
                                     QStringLiteral("Write deterministic light/dark gallery PNGs."),
                                     QStringLiteral("directory"));
    parser.addOption(captureOption);
    QCommandLineOption fontPixelSizeOption(
            QStringLiteral("font-pixel-size"),
            QStringLiteral("Override the application font size for visual QA."),
            QStringLiteral("pixels"));
    parser.addOption(fontPixelSizeOption);
    QCommandLineOption backdropOption(QStringLiteral("backdrop"),
                                      QStringLiteral("Backdrop type: none or mica."),
                                      QStringLiteral("type"), QStringLiteral("none"));
    parser.addOption(backdropOption);
    QCommandLineOption issue272Option(
            QStringLiteral("issue272"),
            QStringLiteral("Live fixture: scrolled text view beside the splitter handle."));
    parser.addOption(issue272Option);
    QCommandLineOption issue272ShotOption(
            QStringLiteral("issue272-shot"),
            QStringLiteral("Save one preview PNG of the #272 fixture and exit."),
            QStringLiteral("file"));
    parser.addOption(issue272ShotOption);
    QCommandLineOption graphicsViewOption(
            QStringLiteral("graphicsview"),
            QStringLiteral("Live fixture: QGraphicsView bare and card-hosted viewports."));
    parser.addOption(graphicsViewOption);
    parser.process(application);

    if (parser.isSet(fontPixelSizeOption)) {
        bool valid = false;
        const int pixels = parser.value(fontPixelSizeOption).toInt(&valid);
        if (!valid || pixels < 8 || pixels > 48) {
            qCritical() << "--font-pixel-size must be an integer from 8 to 48";
            return 1;
        }
        QFont font = application.font();
        font.setPixelSize(pixels);
        application.setFont(font);
    }

    const bool captureMode = parser.isSet(captureOption);
    if (captureMode) {
        // Gallery construction must not schedule hover, caret, popup, or
        // navigation animations before the deterministic capture policy is in
        // force.
        qputenv("WINUI3STYLE_DISABLE_ANIMATIONS", "1");
        QApplication::setCursorFlashTime(0);
    }

    const bool issue272Preview = !captureMode && parser.isSet(issue272ShotOption);
    GalleryWindow window(nullptr, captureMode);
    if (!captureMode && (parser.isSet(issue272Option) || issue272Preview))
        window.showIssue272Fixture();
    if (!captureMode && parser.isSet(graphicsViewOption))
        window.showGraphicsViewFixture();
    window.resize(1180, 780);
    window.show();
    if (issue272Preview) {
        const QString path = parser.value(issue272ShotOption);
        auto *shotTimer = new QTimer(&application);
        shotTimer->setSingleShot(true);
        QObject::connect(shotTimer, &QTimer::timeout, &application, [&window, path, &application] {
            window.grab().save(path, "PNG");
            application.quit();
        });
        shotTimer->start(600);
    }
    if (captureMode) {
        // A persistent QTimer instead of QTimer::singleShot: the transient
        // single-shot timer can leave the dispatcher unable to deliver timers
        // created later in the capture (the settle waits), hanging offscreen
        // runs forever. Keep this timer alive for the whole capture.
        auto *startCapture = new QTimer(&application);
        startCapture->setSingleShot(true);
        // The application is both the timer's parent and the connection
        // context, so the callback can never outlive the objects it reads.
        QObject::connect(startCapture, &QTimer::timeout, &application,
                         [application = &application, window = &window, parser = &parser,
                          captureOption, backdropOption] {
                             const bool saved = window->saveSnapshots(
                                     parser->value(captureOption), parser->value(backdropOption));
                             application->exit(saved ? 0 : 2);
                         });
        startCapture->start(250);
    }
    return application.exec();
}
