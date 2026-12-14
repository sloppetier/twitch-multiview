#include "I18n.h"

#include <QDir>
#include <QDirIterator>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace {
const QString kBase = QStringLiteral("TwitchMultiview");

QString normalized(QString code)
{
    code.replace(QLatin1Char('-'), QLatin1Char('_'));
    return code;
}
} // namespace

QStringList I18n::availableLanguages()
{
    QStringList langs{QStringLiteral("en")};
    QDirIterator it(QStringLiteral(":/i18n"), {kBase + QStringLiteral("_*.qm")}, QDir::Files);
    while (it.hasNext()) {
        it.next();
        const QString name = it.fileName(); // TwitchMultiview_ru.qm
        const QString code = name.mid(kBase.size() + 1, name.size() - kBase.size() - 4);
        if (!code.isEmpty() && !langs.contains(code))
            langs << code;
    }
    const QString en = langs.takeFirst();
    langs.sort();
    langs.prepend(en);
    return langs;
}

QString I18n::displayName(const QString &code)
{
    if (code == QLatin1String("en"))
        return QStringLiteral("English");
    const QLocale loc(code);
    QString name = loc.nativeLanguageName();
    if (name.isEmpty())
        return code;
    name[0] = name[0].toUpper();
    // "pt_BR" -> "Português (Brasil)"
    if (code.contains(QLatin1Char('_')) && !loc.nativeTerritoryName().isEmpty())
        name += QStringLiteral(" (%1)").arg(loc.nativeTerritoryName());
    return name;
}

QString I18n::matchLanguage(const QStringList &requested, const QStringList &available)
{
    for (const QString &req : requested) {
        QString cand = normalized(req);
        while (!cand.isEmpty()) {
            for (const QString &a : available)
                if (a.compare(cand, Qt::CaseInsensitive) == 0)
                    return a;
            const int cut = cand.lastIndexOf(QLatin1Char('_'));
            if (cut < 0)
                break;
            cand.truncate(cut);
        }
    }
    return QStringLiteral("en");
}

QString I18n::resolve(const QString &setting)
{
    const QStringList avail = availableLanguages();
    const QString s = setting.trimmed();
    if (s.isEmpty() || s.compare(QLatin1String(kSystem), Qt::CaseInsensitive) == 0)
        return matchLanguage(QLocale::system().uiLanguages(), avail);
    return matchLanguage({s}, avail);
}

static QString g_currentLanguage = QStringLiteral("en");

QString I18n::current() { return g_currentLanguage; }

void I18n::install(QCoreApplication &app, const QString &code)
{
    g_currentLanguage = code.isEmpty() ? QStringLiteral("en") : code;
    static QTranslator *appTr = nullptr;
    static QTranslator *qtTr = nullptr;
    delete appTr;
    delete qtTr;
    appTr = qtTr = nullptr;

    if (code == QLatin1String("en"))
        return; // source language, nothing to load (Qt's own strings are English too)

    appTr = new QTranslator(&app);
    if (appTr->load(QStringLiteral(":/i18n/%1_%2.qm").arg(kBase, code)))
        app.installTranslator(appTr);
    else {
        delete appTr;
        appTr = nullptr;
    }

    // Qt's own texts (standard dialog buttons, file dialog...). Embedded copy first, then the
    // translations next to the executable / in the Qt installation. Missing is not an error.
    qtTr = new QTranslator(&app);
    const QString appDir = QCoreApplication::applicationDirPath();
    const QLocale loc(code);
    for (const QString &dir : {QStringLiteral(":/translations"), appDir + QStringLiteral("/translations"),
                               appDir + QStringLiteral("/../translations"), appDir + QStringLiteral("/../share/qt6/translations"),
                               QLibraryInfo::path(QLibraryInfo::TranslationsPath)}) {
        if (qtTr->load(loc, QStringLiteral("qtbase"), QStringLiteral("_"), dir)) {
            app.installTranslator(qtTr);
            return;
        }
    }
    delete qtTr;
    qtTr = nullptr;
}
