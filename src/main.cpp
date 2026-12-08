#include "AppPaths.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "StreamlinkInstaller.h"
#include "StreamlinkManager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QTranslator>
#include <QPalette>
#include <QStyleFactory>
#include <QTextStream>

#include <cstdio>

namespace {
void applyDarkPalette(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    const QColor base(24, 24, 27), window(31, 31, 35), text(239, 239, 241), accent(145, 70, 255);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, window);
    p.setColor(QPalette::ToolTipBase, base);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, window);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::red);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, accent.lighter(130));
    p.setColor(QPalette::PlaceholderText, QColor(130, 130, 140));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(110, 110, 118));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(110, 110, 118));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(110, 110, 118));
    app.setPalette(p);
}

// Russian texts for Qt's own dialogs/buttons (QFileDialog, QMessageBox, context menus).
void installQtTranslations(QApplication &app)
{
    auto *tr = new QTranslator(&app);
    const QString appDir = QCoreApplication::applicationDirPath();
    for (const QString &dir : {QLibraryInfo::path(QLibraryInfo::TranslationsPath), appDir + QStringLiteral("/translations"),
                               appDir + QStringLiteral("/../translations")}) {
        if (tr->load(QLocale(QLocale::Russian), QStringLiteral("qtbase"), QStringLiteral("_"), dir)) {
            app.installTranslator(tr);
            return;
        }
    }
    delete tr;
}

// Headless installer: TwitchMultiview --install-streamlink [-platform offscreen]
int runHeadlessInstall(QApplication &app)
{
    AppSettings settings;
    settings.load();
    QTextStream out(stdout);
    StreamlinkInstaller installer(settings.proxy);
    int lastPct = -1;
    QObject::connect(&installer, &StreamlinkInstaller::status, [&out](const QString &s) {
        out << s << Qt::endl;
    });
    QObject::connect(&installer, &StreamlinkInstaller::progress, [&](qint64 r, qint64 t) {
        if (t <= 0)
            return;
        const int pct = int(r * 100 / t);
        if (pct / 10 != lastPct / 10) {
            out << "  " << pct << "%" << Qt::endl;
            lastPct = pct;
        }
    });
    int rc = 1;
    QObject::connect(&installer, &StreamlinkInstaller::finished, [&](bool ok, const QString &msg) {
        out << (ok ? "OK: " : "ERROR: ") << msg << Qt::endl;
        rc = ok ? 0 : 1;
        app.quit();
    });
    installer.start();
    app.exec();
    return rc;
}
}

int main(int argc, char *argv[])
{
    // HiDPI: Qt 6 scales automatically; keep fractional factors (125%/150%/175%) exact.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    // Video goes from streamlink to the player over 127.0.0.1; make sure a system
    // http_proxy variable never intercepts that local connection (FFmpeg honours it).
    qputenv("no_proxy", "127.0.0.1,localhost," + qgetenv("no_proxy"));
    qputenv("NO_PROXY", "127.0.0.1,localhost," + qgetenv("NO_PROXY"));

    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("TwitchMultiview"));
    QApplication::setApplicationName(QStringLiteral("TwitchMultiview"));
    QApplication::setApplicationDisplayName(QStringLiteral("Twitch Multiview"));
    QApplication::setApplicationVersion(QStringLiteral(TMV_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("twitch-multiview"));
    AppPaths::init();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Twitch multi-stream viewer (Qt + Streamlink)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption channelsOpt(QStringLiteral("channels"), QStringLiteral("Comma separated channels to open."),
                                   QStringLiteral("list"));
    QCommandLineOption layoutOpt(QStringLiteral("layout"),
                                 QStringLiteral("Layout: 1x1, 2x1, 1x2, 2x2, 3x3, main-right, main-bottom, auto."),
                                 QStringLiteral("id"));
    QCommandLineOption noRestoreOpt(QStringLiteral("no-restore"), QStringLiteral("Do not reopen saved channels."));
    QCommandLineOption installOpt(QStringLiteral("install-streamlink"),
                                  QStringLiteral("Download/update the bundled Streamlink and exit."));
    QCommandLineOption printCmdOpt(QStringLiteral("print-command"),
                                   QStringLiteral("Print the streamlink command line for a channel and exit."),
                                   QStringLiteral("channel"));
    parser.addOptions({channelsOpt, layoutOpt, noRestoreOpt, installOpt, printCmdOpt});
    parser.process(app);

    if (parser.isSet(installOpt))
        return runHeadlessInstall(app);

    if (parser.isSet(printCmdOpt)) {
        AppSettings settings;
        settings.load();
        StreamlinkManager manager(&settings);
        const QStringList args = manager.buildStreamArgs(parser.value(printCmdOpt), settings.defaultQuality);
        QTextStream(stdout) << manager.describeCommand(args) << Qt::endl;
        return 0;
    }

    applyDarkPalette(app);
    installQtTranslations(app);

    StartupOptions opts;
    if (parser.isSet(channelsOpt))
        opts.channels = parser.value(channelsOpt).split(QLatin1Char(','), Qt::SkipEmptyParts);
    opts.layoutId = parser.value(layoutOpt);
    opts.noRestore = parser.isSet(noRestoreOpt);

    MainWindow w(opts);
    w.show();
    return app.exec();
}
