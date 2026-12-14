#include "AppPaths.h"
#include "AppSettings.h"
#include "I18n.h"
#include "MainWindow.h"
#include "StreamlinkInstaller.h"
#include "StreamlinkManager.h"
#include "TwitchAuth.h"
#include "Updater.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QSslConfiguration>
#include <QLibraryInfo>
#include <QTranslator>
#include <QPalette>
#include <QStyleFactory>
#include <QTextStream>

#include <cstdio>
#ifdef TMV_STATIC_BUILD
#include <fontconfig/fontconfig.h>
#endif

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
#ifdef TMV_STATIC_BUILD
// Number of fonts fontconfig can see (0 on systems whose fontconfig setup the static
// library cannot read, or that have no fonts at all).
int systemFontCount()
{
    FcPattern *pat = FcPatternCreate();
    FcObjectSet *os = FcObjectSetBuild(FC_FILE, nullptr);
    FcFontSet *fs = FcFontList(nullptr, pat, os);
    const int n = fs ? fs->nfont : 0;
    if (fs) FcFontSetDestroy(fs);
    FcObjectSetDestroy(os);
    FcPatternDestroy(pat);
    return n;
}
#endif

// The static Linux build has nothing from the build machine at run time: find the
// distribution's CA bundle ourselves (every distro keeps it somewhere else) and make
// sure there is at least one font.
void setupPlatformFallbacks()
{
#if defined(Q_OS_LINUX)
    QStringList bundles;
    const QString envFile = qEnvironmentVariable("SSL_CERT_FILE");
    if (!envFile.isEmpty())
        bundles << envFile;
    bundles << QStringLiteral("/etc/ssl/certs/ca-certificates.crt")     // Debian, Ubuntu, Arch, Gentoo
            << QStringLiteral("/etc/pki/tls/certs/ca-bundle.crt")       // Fedora, RHEL
            << QStringLiteral("/etc/ssl/ca-bundle.pem")                 // openSUSE
            << QStringLiteral("/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem")
            << QStringLiteral("/etc/ssl/cert.pem")                      // Alpine, Void
            << QStringLiteral("/etc/ca-certificates/extracted/tls-ca-bundle.pem")
            << QStringLiteral("/var/lib/ca-certificates/ca-bundle.pem");
    for (const QString &file : std::as_const(bundles)) {
        if (!QFileInfo(file).isReadable())
            continue;
        QSslConfiguration conf = QSslConfiguration::defaultConfiguration();
        if (conf.addCaCertificates(file, QSsl::Pem)) {
            QSslConfiguration::setDefaultConfiguration(conf);
            break;
        }
    }
#endif
#ifdef TMV_STATIC_BUILD
    const bool noFonts = systemFontCount() == 0;
#else
    const bool noFonts = QFontDatabase::families().isEmpty();
#endif
    if (noFonts && QFile::exists(QStringLiteral(":/fonts/fallback.ttf"))) {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/fallback.ttf"));
        const QStringList fam = QFontDatabase::applicationFontFamilies(id);
        if (!fam.isEmpty())
            QApplication::setFont(QFont(fam.first(), 10));
    }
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
// Headless updater: --check-update prints what an update would do; --self-update also applies it.
int runHeadlessUpdate(QApplication &app, bool apply)
{
    AppSettings settings;
    settings.load();
    QTextStream out(stdout);
    const UpdateTarget target = UpdateTarget::current();
    out << "current: " << target.currentVersion << " variant: " << (target.variant.isEmpty() ? QStringLiteral("-") : target.variant)
        << " proxy: " << (settings.proxy.isEnabled() ? QStringLiteral("on") : QStringLiteral("off")) << Qt::endl;
    UpdateChecker checker(settings.proxy, target, I18n::current());
    int rc = 1;
    QObject::connect(&checker, &UpdateChecker::finished, [&](const UpdateCheckResult &res) {
        if (res.status == UpdateCheckResult::Error) {
            out << "ERROR: " << res.error << Qt::endl;
            app.exit(1);
            return;
        }
        if (res.status == UpdateCheckResult::UpToDate) {
            out << "up to date" << Qt::endl;
            app.exit(0);
            return;
        }
        out << "available: " << res.latestVersion << " " << res.releasePage << Qt::endl;
        if (!res.canAutoUpdate) {
            out << "manual update only: " << res.manualReason << Qt::endl;
            app.exit(apply ? 2 : 0);
            return;
        }
        for (const UpdateCore::PlanItem &it : res.plan.items) {
            if (it.action == UpdateCore::Action::Keep)
                continue;
            out << (it.action == UpdateCore::Action::Download ? "  download " : "  remove   ") << it.file.path;
            if (it.action == UpdateCore::Action::Download)
                out << " (" << it.file.downloadSize << " bytes)";
            out << Qt::endl;
        }
        out << "plan: " << res.plan.downloads << " files to download, " << res.plan.downloadBytes << " bytes, "
            << res.plan.removals << " to remove" << (res.streamlinkUpdate ? ", bundled Streamlink update" : "") << Qt::endl;
        if (!apply) {
            app.exit(0);
            return;
        }
        auto *inst = new UpdateInstaller(settings.proxy, target, res, &app);
        QObject::connect(inst, &UpdateInstaller::finished, [&](bool ok, const QString &err) {
            QString msg = err;
            if (msg.startsWith(UpdateInstaller::notWritableMarker()))
                msg = QStringLiteral("the application folder cannot be written: ") + msg.mid(UpdateInstaller::notWritableMarker().size());
            out << (ok ? QStringLiteral("OK: updated to %1").arg(res.latestVersion) : QStringLiteral("ERROR: ") + msg) << Qt::endl;
            app.exit(ok ? 0 : 1);
        });
        inst->start();
    });
    checker.check();
    rc = app.exec();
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
    TwitchAuth::cleanupStaleConfigs(); // leftovers (token files) of a crashed run

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Twitch multi-stream viewer (Qt + Streamlink)"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption channelsOpt(QStringLiteral("channels"), QStringLiteral("Comma separated channels to open."),
                                   QStringLiteral("list"));
    QCommandLineOption layoutOpt(QStringLiteral("layout"),
                                 QStringLiteral("Layout: 1x1, 2x1, 1x2, 2x2, 3x3, main-right, main-bottom, main-corner, auto."),
                                 QStringLiteral("id"));
    QCommandLineOption noRestoreOpt(QStringLiteral("no-restore"), QStringLiteral("Do not reopen saved channels."));
    QCommandLineOption installOpt(QStringLiteral("install-streamlink"),
                                  QStringLiteral("Download/update the bundled Streamlink and exit."));
    QCommandLineOption printCmdOpt(QStringLiteral("print-command"),
                                   QStringLiteral("Print the streamlink command line for a channel and exit."),
                                   QStringLiteral("channel"));
    QCommandLineOption langOpt(QStringLiteral("lang"),
                               QStringLiteral("UI language for this run: system, or a code such as en, ru."),
                               QStringLiteral("code"));
    QCommandLineOption checkUpdOpt(QStringLiteral("check-update"),
                                   QStringLiteral("Check GitHub for a newer version, print the update plan and exit."));
    QCommandLineOption selfUpdOpt(QStringLiteral("self-update"),
                                  QStringLiteral("Download and install the newest version (only changed files) and exit."));
    parser.addOptions({channelsOpt, layoutOpt, noRestoreOpt, installOpt, printCmdOpt, langOpt, checkUpdOpt, selfUpdOpt});
    parser.process(app);

    // UI language: --lang > saved setting > system locale > English.
    {
        AppSettings langSettings;
        langSettings.load();
        const QString requested = parser.isSet(langOpt) ? parser.value(langOpt) : langSettings.language;
        I18n::install(app, I18n::resolve(requested));
    }

    setupPlatformFallbacks();
    // leftovers of a previous update (*.tmv-old files that were still in use, staging folder)
    {
        const UpdateTarget t = UpdateTarget::current();
        if (!t.appImagePath.isEmpty())
            UpdateCore::cleanupOldFiles(QFileInfo(t.appImagePath).absolutePath(), false);
        else if (!t.variant.isEmpty())
            UpdateCore::cleanupOldFiles(t.appDir, true);
    }
    if (parser.isSet(checkUpdOpt) || parser.isSet(selfUpdOpt))
        return runHeadlessUpdate(app, parser.isSet(selfUpdOpt));
    if (parser.isSet(installOpt))
        return runHeadlessInstall(app);

    if (parser.isSet(printCmdOpt)) {
        AppSettings settings;
        settings.load();
        StreamlinkManager manager(&settings);
        // with an account token the real command carries --config <private temp file>
        const QStringList args = manager.buildStreamArgs(
            parser.value(printCmdOpt), settings.defaultQuality,
            settings.twitchToken.isEmpty() ? QString() : QStringLiteral("<temp config with the Twitch token>"));
        QTextStream(stdout) << manager.describeCommand(args) << Qt::endl;
        return 0;
    }

    applyDarkPalette(app);

    StartupOptions opts;
    if (parser.isSet(channelsOpt))
        opts.channels = parser.value(channelsOpt).split(QLatin1Char(','), Qt::SkipEmptyParts);
    opts.layoutId = parser.value(layoutOpt);
    opts.noRestore = parser.isSet(noRestoreOpt);

    MainWindow w(opts);
    w.show();
    return app.exec();
}
