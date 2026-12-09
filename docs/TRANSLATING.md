# Translating Twitch Multiview

🇬🇧 English · 🇷🇺 [Краткая версия на русском — внизу](#на-русском)

The UI is translated with the standard Qt tooling (`tr()` + Qt Linguist `.ts` files):

* The **source strings in the code are English**, so English needs no file.
* Each other language is one file: `translations/TwitchMultiview_<code>.ts` (currently `ru`).
* At build time CMake compiles every `.ts` into a `.qm` and **embeds it into the executable**
  (`:/i18n/TwitchMultiview_<code>.qm`). That is why the AppImage, the static Linux binary and the Windows build
  need no extra files.
* The language list in Settings → Interface is **discovered automatically** from the embedded `.qm` files
  (the name is shown in the language itself, e.g. "Deutsch"). **No C++ changes are needed for a new language.**
* Qt's own texts (buttons like *OK/Cancel*, file dialogs) come from Qt's `qtbase_<code>.qm`; the build embeds it
  automatically when your Qt installation ships it (`<qt>/translations`).

## Requirements

* Qt 6 with **Linguist Tools** (`lupdate`, `lrelease`) — Debian/Ubuntu: `sudo apt install qt6-tools-dev qt6-tools-dev-tools`
  (Windows/macOS Qt from the online installer includes them).
* **Qt Linguist** (the GUI editor) — Debian/Ubuntu: `qt6-tools-dev` or `linguist-qt6`; or edit the XML by hand.
* A configured build directory, e.g. `cmake -S . -B build -G Ninja` (see the README).

## Add a new language

Let's say you add German (`de`; use `pt_BR`, `zh_CN`, … if you need a regional variant — the file name decides the code).

1. **Register the language** in `CMakeLists.txt`:

   ```cmake
   set(TMV_LANGUAGES ru de)
   ```

2. **Generate the template** (this scans the sources and creates `translations/TwitchMultiview_de.ts`):

   ```bash
   cmake -S . -B build -G Ninja
   cmake --build build --target update_translations
   ```

3. **Set the target language** in the new file: either open it in Linguist (it asks for the language), or change
   the second line of the file by hand to `<TS version="2.1" language="de_DE">`.
   (It matters for plural forms and spell checking; lupdate keeps this attribute afterwards.)

4. **Translate**: open `translations/TwitchMultiview_de.ts` in Qt Linguist (`linguist translations/TwitchMultiview_de.ts`)
   and fill in every message; press *Ctrl+Enter* to mark it done. Hints:
   * Keep placeholders exactly: `%1`, `%2`, `%n` — they are replaced by the program (names, numbers, paths).
   * Keep accelerator `&` (e.g. `&File`) if the source has one; pick a different letter if it clashes in your language.
   * Keep `\n`, HTML tags (`<b>…</b>`) and the keyboard shortcuts text unchanged.
   * The *context* (the class name, e.g. `SettingsDialog`) and the *comment* show where the string appears.
   * Untranslated ("unfinished") messages are not an error: they fall back to English.

5. **Build and test**:

   ```bash
   cmake --build build
   ./build/TwitchMultiview --lang de          # force the language for one run
   ```

   Also check *Settings → Interface → Language* (restart is required after changing it) and `--lang system` with
   `LANG=de_DE.UTF-8 ./build/TwitchMultiview`. Look for texts that are cut off in buttons/columns —
   translations are often longer than English.

6. **Optional**: add `Name[de]=` / `Comment[de]=` lines to `resources/twitch-multiview.desktop`.

7. **Send a pull request** with `CMakeLists.txt` (one word in `TMV_LANGUAGES`) and `translations/TwitchMultiview_de.ts`.
   Don't commit build output. Mention in the PR how complete the translation is
   (`lupdate` prints it, or look at the status bar in Linguist).

## Update translations after strings change

When you change, add or remove user-visible strings (`tr("…")`) in the code:

```bash
cmake --build build --target update_translations      # runs lupdate for all languages in TMV_LANGUAGES
```

New strings appear as `type="unfinished"` in every `.ts` file; changed strings keep their old translation as a
(fuzzy) suggestion. Translate the unfinished ones (Linguist: *Ctrl+Shift+U* jumps to the next unfinished message) and
commit the `.ts` files together with the code change. To list what is missing:

```bash
grep -c 'type="unfinished"' translations/TwitchMultiview_*.ts
```

Rules for code authors: write **English** text in `tr("…")` (never concatenate sentences — use `%1`),
use `QCoreApplication::translate("Context", "…")` outside `QObject` classes, and never put user-visible
text in `QStringLiteral` without `tr()`.

## How the language is chosen

In this order: `--lang <code>` on the command line → the setting *Settings → Interface → Language*
(stored as `ui/language`) → the system UI language (`LANG`, Windows display language) → English.
`--lang system` means "use the system language", `--lang en` forces English. A regional code falls back to
the base language (`de_AT` → `de`).

## На русском

Интерфейс переводится стандартными средствами Qt: исходные строки в коде — английские, каждый язык — один файл
`translations/TwitchMultiview_<код>.ts`. При сборке CMake превращает `.ts` в `.qm` и **встраивает в исполняемый файл**,
список языков в настройках строится автоматически — править C++ для нового языка не нужно.

**Добавить язык** (на примере `de`):

1. В `CMakeLists.txt`: `set(TMV_LANGUAGES ru de)`.
2. `cmake -S . -B build -G Ninja && cmake --build build --target update_translations` — создаст
   `translations/TwitchMultiview_de.ts`.
3. Укажите язык перевода: откройте файл в Qt Linguist (спросит сам) или вручную замените вторую строку на
   `<TS version="2.1" language="de_DE">`.
4. Переведите все сообщения в `linguist translations/TwitchMultiview_de.ts` (сохраняйте `%1`, `%n`, `&`, HTML-теги;
   непереведённое показывается по-английски).
5. `cmake --build build && ./build/TwitchMultiview --lang de` — проверка; также *Настройки → Интерфейс → Язык*
   (после смены нужен перезапуск).
6. Отправьте pull request: `CMakeLists.txt` + `translations/TwitchMultiview_de.ts`.

**Обновить перевод после изменения строк в коде**: `cmake --build build --target update_translations`, затем
переведите новые сообщения (`type="unfinished"`) в Linguist и закоммитьте `.ts` вместе с изменением кода.
Выбор языка: `--lang` → настройка → язык системы → английский.
