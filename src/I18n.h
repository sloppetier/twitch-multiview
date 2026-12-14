#pragma once
#include <QCoreApplication>
#include <QString>
#include <QStringList>

// UI language handling. Source strings in the code are English; every other language is a
// Qt translation file (translations/TwitchMultiview_<code>.ts) that CMake compiles with lrelease
// and embeds into the executable as :/i18n/TwitchMultiview_<code>.qm. Languages are discovered
// from those embedded files, so adding a language needs no C++ changes (see docs/TRANSLATING.md).
namespace I18n {

// Codes of all available UI languages ("en" first, then the embedded translations, sorted).
QStringList availableLanguages();

// Native name for the language selector, e.g. "English", "Русский".
QString displayName(const QString &code);

// Picks the best language for a list of preferred locales such as {"ru-RU", "en-US"}.
// Returns one of `available`; falls back to "en".
QString matchLanguage(const QStringList &requested, const QStringList &available);

// setting: "system" / "" (use the system locale), or an explicit code like "ru".
// Returns the code that will really be used.
QString resolve(const QString &setting);

// Installs the application translation and Qt's own (qtbase) translation for `code`.
void install(QCoreApplication &app, const QString &code);

// Code of the installed UI language ("en" before install()).
QString current();

constexpr const char *kSystem = "system";

} // namespace I18n
