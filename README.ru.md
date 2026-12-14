# Twitch Multiview — мультипросмотр Twitch на Qt 6 + Streamlink

🇬🇧 [English](README.md) · 🇷🇺 **Русский**

<img src="docs/screenshots/hero-main-corner-8-streams.jpg" alt="Twitch Multiview в Windows: раскладка «Главная + справа и снизу», 8 трансляций" width="100%">

Десктопное приложение (Windows / Linux) для одновременного просмотра нескольких трансляций Twitch.
Чистый Qt 6 Widgets / C++17, без Electron и без Python внутри приложения. Streamlink приложение
скачивает и ставит **само, в свою папку** (официальные портативные сборки, Python на компьютере не нужен).

## Скриншоты

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/grid-2x2.jpg" alt="Раскладка «Сетка 2 × 2»"><br><sub><b>Сетка 2×2</b> — четыре трансляции</sub></td>
    <td width="50%"><img src="docs/screenshots/grid-3x3.jpg" alt="Раскладка «Сетка 3 × 3»"><br><sub><b>Сетка 3×3</b> — девять трансляций</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/layout-main-right.jpg" alt="Раскладка «Главная + справа»"><br><sub><b>Главная + справа</b> — большая трансляция и три маленькие справа</sub></td>
    <td width="50%"><img src="docs/screenshots/layout-main-corner-after-swap.jpg" alt="«Главная + справа и снизу» после смены главной"><br><sub><b>Смена главной по клику</b> — шахматы стали главной трансляцией (потоки не перезапускаются)</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/settings-interface-ru.png" alt="Настройки, вкладка «Интерфейс», выбор языка"><br><sub><b>Настройки → Интерфейс</b> — язык интерфейса: Системный / English / Русский</sub></td>
    <td width="50%"><img src="docs/screenshots/main-corner-en.jpg" alt="Английский интерфейс, «Главная + справа и снизу»"><br><sub><b>Английский интерфейс</b> — та же раскладка «Главная + справа и снизу»</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/settings-twitch-ru.png" alt="Настройки, вкладка «Аккаунт Twitch»"><br><sub><b>Настройки → Аккаунт Twitch</b> — вход по auth-token: без рекламы и сабовые трансляции</sub></td>
    <td width="50%"><img src="docs/screenshots/followed-panel-ru.png" alt="Панель «Подписки»"><br><sub><b>Вид → Каналы-подписки (F2)</b> — сначала те, кто в эфире; фильтр; двойной клик — добавить</sub></td>
  </tr>
</table>

## Скачать

Готовые сборки — на странице [Releases](https://github.com/sloppetier/twitch-multiview/releases).

| Файл | Для чего | Streamlink |
|---|---|---|
| `TwitchMultiview-<версия>-windows-x64-portable.zip` | **Windows 10/11 x64**, распаковать и запустить `TwitchMultiview.exe` (портативно, данные в `data/`) | скачается приложением при первом запуске (~85 МБ) |
| `TwitchMultiview-<версия>-windows-x64-full.zip` | то же, но **работает сразу и без интернета для установки** | уже лежит в `data/streamlink` |
| `TwitchMultiview-<версия>-x86_64.AppImage` | **Linux, обычный десктоп** (X11/Wayland), вывод видео на GPU, нужен glibc ≥ 2.39 (Ubuntu 24.04+, Debian 13, Fedora 40+, Arch) | скачается приложением |
| `TwitchMultiview-<версия>-linux-x86_64-static.tar.gz` | **Linux на чём угодно** (старые дистрибутивы, Alpine, минимальные системы): один статический файл, не зависит от glibc и системных библиотек; видео рисуется на CPU, звук — PulseAudio/PipeWire | скачается приложением (нужен glibc ≥ 2.28) или системный `streamlink` + `ffmpeg` (укажите путь в настройках) |
| `TwitchMultiview-<версия>-linux-x86_64-static-full.tar.gz` | то же + Streamlink внутри, готово к работе без загрузки | уже в `data/streamlink` (нужен glibc ≥ 2.28) |
| `SHA256SUMS.txt` | контрольные суммы всех файлов: `sha256sum -c SHA256SUMS.txt` | |

Как выбрать: Windows → *portable* или *full*; современный Linux с видеокартой → AppImage; всё остальное → *static*.
Сторонние компоненты и их лицензии: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Возможности

* **Плитки-трансляции**: поле канала (имя или ссылка `twitch.tv/...`), выбор качества
  (`best`, `1080p60`, `720p60`, `720p`, `480p`, …, `audio_only`; после запуска список заменяется
  реальными вариантами канала), звук вкл/выкл, громкость, перезапуск, «сделать главной», развернуть, закрыть.
* **Звук только у одной плитки** (опционально): клик по видео переключает звук на эту плитку,
  активная плитка подсвечивается фиолетовой рамкой.
* **Раскладки** (меню «Вид», Ctrl+1…9, или список на панели): 1×1, 2 рядом (2×1), 2 друг над другом (1×2),
  сетка 2×2, сетка 3×3, «главная + справа», «главная + снизу», **«главная + справа и снизу»**, авто-сетка
  (подбирает число колонок под количество потоков и форму окна).
* **«Главная + справа и снизу»** (Ctrl+8): большая главная трансляция в левом верхнем углу, маленькие —
  колонкой справа и рядом снизу (буква «Г»). Сетка k×k, главная занимает (k−1)×(k−1): до 6 потоков — 3×3
  (5 маленьких), до 8 — 4×4 (7 маленьких), до 10 — 5×5 и т. д. Сначала заполняется правая колонка, затем
  нижний ряд (справа налево); пока нижний ряд пуст, главная занимает всю высоту.
* **Смена главной по клику**: во всех раскладках «Главная + …» клик по маленькой плитке меняет её местами
  с главной. Потоки не перезапускаются (виджеты только перемещаются), **звук переходит к новой главной**
  (при включённом «звук только у одной плитки» остальные заглушаются). Клик по самой главной — просто
  звук ей. Средняя кнопка мыши / кнопка ↑ на плитке делают то же самое. При смене раскладки видео не перезапускается; плитки, которые не
  помещаются в раскладку, останавливаются и сами запускаются, когда снова становятся видимыми.
  Двойной клик по пустому слоту — добавить канал.
* **Полный экран** окна (F11) и **одной плитки** (двойной клик по видео / кнопка на плитке; Esc — выход).
* **Прокси**: нет / HTTP / SOCKS5 (хост, порт, логин, пароль, «DNS через прокси» = `socks5h://`).
  Передаётся в streamlink как `--http-proxy …` и используется приложением при скачивании Streamlink
  (QNetworkProxy). Есть кнопка «Проверить».
* Опции Twitch: низкая задержка (`--twitch-low-latency`), свои доп. аргументы streamlink.
  Реклама вырезается самим Streamlink; с аккаунтом Twitch (Turbo/подписка) её нет вовсе — см.
  [Аккаунт Twitch](#аккаунт-twitch-просмотр-без-рекламы-сабовые-трансляции).
* Панель **«Подписки»** (F2): каналы из ваших подписок в эфире и вне эфира, фильтр, двойной клик — добавить; см.
  [Каналы-подписки](#каналы-подписки).
* **Автопереподключение**: оффлайн-каналы проверяются каждые N секунд, оборвавшийся поток перезапускается.
* **Сохранение**: окно, раскладка, открытые каналы, качество, громкость, у какой плитки звук,
  все настройки (QSettings, INI-файл). Всё восстанавливается при запуске.
* Журнал streamlink/ffmpeg (Ctrl+L) — там видна полная командная строка (пароль прокси скрыт).
* **Языки интерфейса**: English и Русский; выбор в «Настройки → Интерфейс» (Системный / English / Русский),
  по умолчанию — язык системы, для незнакомых языков — английский. Новые языки добавляются без правки C++-кода:
  [docs/TRANSLATING.md](docs/TRANSLATING.md).
* Тёмная тема, HiDPI (дробные масштабы 125/150/175 % без округления).

Горячие клавиши: Ctrl+N — добавить, F5 — перезапустить все, F11 — полный экран, Ctrl+H — скрыть
панели плиток, Ctrl+L — журнал, F2 — подписки, Ctrl+, — настройки, средняя кнопка мыши по видео — сделать главной.

## Как это работает

```
streamlink --stdout https://www.twitch.tv/<канал> <качество> [--http-proxy …]
   └─(pipe)→ ffmpeg -i pipe:0 -c copy -f mpegts pipe:1      # ремукс без перекодирования
        └─→ LiveStreamBuffer (QIODevice) → QMediaPlayer::setSourceDevice → QVideoWidget
```

* Воспроизведение — **Qt Multimedia (FFmpeg-бэкенд Qt 6.5+)**, с аппаратным декодированием
  (Windows: D3D11VA — подходит и RTX 5070, и Radeon 780M; Linux: VA-API/CUDA, если есть драйвер).
* Почему через ffmpeg-ремукс: Twitch всё чаще отдаёт потоки во **fragmented MP4**. FFmpeg-бэкенд Qt
  после открытия всегда делает seek в начало, а MP4-демуксер на живом потоке после этого ломается
  (проверено: и через `--player-external-http`, и через QIODevice). В MPEG-TS этой проблемы нет,
  поэтому поток копируется (`-c copy`, нагрузка ~0) в MPEG-TS. ffmpeg берётся из той же портативной
  сборки Streamlink (в Windows-сборке он есть, для Linux ставится вариант AppImage `streamlink+ffmpeg`).
  Если ffmpeg не найден, потоки в MPEG-TS всё равно работают, fMP4 — нет (пишется в журнал).
* Никаких локальных HTTP-портов: видео идёт через pipe, так что нет вопросов от брандмауэра.
* Процессы streamlink/ffmpeg гарантированно завершаются вместе с плиткой и приложением:
  Linux — отдельная группа процессов + `PR_SET_PDEATHSIG`; Windows — Job Object с `KILL_ON_JOB_CLOSE`
  (убивает и python.exe, который запускает `streamlink.exe`).

### Установка Streamlink приложением

При первом запуске (или «Streamlink → Установить / обновить», или в настройках) приложение берёт
последний релиз через GitHub API:

| ОС | Репозиторий | Файл | Что делается |
|---|---|---|---|
| Windows | `streamlink/windows-builds` | `streamlink-<ver>-py3xx-x86_64.zip` (~85 МБ) | распаковка встроенной библиотекой **miniz** (один .c файл в `third_party/`), ищется `bin\streamlink.exe` и `ffmpeg\ffmpeg.exe` |
| Linux | `streamlink/streamlink-appimage` | `streamlink+ffmpeg-<ver>-…-x86_64.AppImage` (~90 МБ) | `chmod +x`, затем `--appimage-extract` (FUSE не нужен ни сейчас, ни при запуске), используется `squashfs-root/AppRun` |

Установка идёт во временную папку, проверяется `streamlink --version`, и только потом атомарно
заменяет старую версию. Прогресс скачивания показывается; загрузка идёт через прокси, если он задан.
Можно указать свой путь к streamlink (и к ffmpeg) в настройках.

Почему miniz, а не `tar.exe` из Windows: `tar` есть только в Windows 10 1803+, его могут
урезать политики/антивирусы, и у него проблемы с не-ASCII путями профиля; miniz — 1 файл, MIT,
компилируется на всех платформах (и покрыт самотестом — распаковка настоящего zip Streamlink).

Где лежат данные:
* Windows-сборка из `build-windows.ps1` — **портативная**: рядом с exe лежит `portable.txt`,
  поэтому настройки и Streamlink хранятся в `.\data\`. Удалите `portable.txt`, чтобы использовать
  `%LOCALAPPDATA%\TwitchMultiview`.
* Linux: `~/.local/share/TwitchMultiview/` (Streamlink) и `~/.config/TwitchMultiview/TwitchMultiview.ini`.

## Аккаунт Twitch (просмотр без рекламы, сабовые трансляции)

Streamlink лишь вырезает рекламные сегменты. Если вы вошли в аккаунт с **Twitch Turbo** или вы **подписчик** канала,
Twitch сам не показывает рекламу, а трансляции «только для подписчиков» открываются. Веб-вида в приложении нет,
поэтому вход делается через cookie браузера: в **Настройки → Аккаунт Twitch** вставьте значение cookie `auth-token`.

<img src="docs/screenshots/settings-twitch-ru.png" alt="Настройки, вкладка «Аккаунт Twitch»" width="520">

1. Войдите на twitch.tv в браузере.
2. Нажмите **F12** → **Application** («Приложение», Chrome/Edge) или **Storage** («Хранилище», Firefox) → **Cookies** → `https://www.twitch.tv`.
3. Скопируйте **Value** cookie `auth-token` и вставьте в поле (префикс `OAuth ` и кавычки убираются сами).
4. Нажмите **Проверить**: приложение обращается к `https://id.twitch.tv/oauth2/validate` (с учётом ваших настроек
   прокси) и показывает имя аккаунта. Затем **Сохранить**; запущенные трансляции можно сразу перезапустить,
   новые используют аккаунт автоматически.

**Внимание:** токен даёт полный доступ к вашему аккаунту Twitch. Никому его не передавайте. Если он утёк —
выйдите из twitch.tv на всех устройствах (Безопасность и конфиденциальность → Выйти везде).

Как обрабатывается токен:

* **Хранение — никогда не в INI с настройками.** Windows: зашифрован через **DPAPI** (`CryptProtectData`, привязан
  к вашей учётной записи Windows; в настройках лежит только base64 от зашифрованного блока, поэтому портативный
  режим работает как обычно). Linux: отдельный файл `twitch-token` в папке данных (`~/.local/share/TwitchMultiview/`),
  создаётся атомарно с правами `0600`. «Выйти / очистить» удаляет его. В INI кэшируется только (не секретное) имя
  аккаунта — для строки состояния.
* **Передача Streamlink — не в командной строке** (её видят все процессы компьютера). Для каждой трансляции приложение
  пишет приватный временный конфиг (`0600`, в каталоге `0700` внутри `$XDG_RUNTIME_DIR` или `%TEMP%`) со строкой
  `twitch-api-header=Authorization=OAuth <токен>` и запускает Streamlink с `--config <файл>`. Файл удаляется, как
  только Streamlink его прочитал, при завершении процесса, а устаревшие файлы чистятся при запуске. В журнале
  (Ctrl+L) токен замаскирован.
* В конфиге есть и `webbrowser=false`: иначе с недействительным токеном Streamlink открывал бы видимое окно Chrome
  за client-integrity токеном. (Следствие: токен, для которого Twitch дополнительно требует проверку целостности,
  использовать нельзя — это покажется ошибкой на плитке.)
* Если Twitch отклонил токен, плитка показывает «Twitch отклонил токен аккаунта — проверьте его в Настройки →
  Аккаунт Twitch» и не перезапускается в цикле. Обычная причина — истёкший токен; скопируйте свежий cookie.
* Без токена всё работает как раньше (просмотр без аккаунта, реклама вырезается Streamlink).

## Каналы-подписки

Если аккаунт Twitch настроен (см. выше), **Вид → Каналы-подписки** (**F2**) открывает боковую панель с каналами,
на которые вы подписаны: сверху те, что в эфире (по числу зрителей; аватар, имя, игра, зрители; название трансляции —
во всплывающей подсказке), ниже — не в эфире (по имени, сворачивается). Строка фильтра ищет по имени и игре.

<img src="docs/screenshots/followed-panel-ru.png" alt="Панель «Подписки»" width="260">

* **Двойной клик** (или Enter, или кнопка **+**) добавляет канал в раскладку. Если он уже открыт, его плитка выводится
  вперёд и подсвечивается. Правая кнопка: добавить, открыть на twitch.tv в браузере, копировать имя.
* Пока панель открыта, список сам обновляется каждые 2 минуты (**Настройки → Интерфейс**: 1–60 мин или только вручную)
  и по кнопке ⟳; внизу — «Обновлено в чч:мм». Канал, только что вышедший в эфир, получает метку **NEW**, в заголовке
  панели — число каналов в эфире, а в строке состояния — сообщение (отключается в настройках).
* Без токена панель показывает подсказку со ссылкой на **Настройки → Аккаунт Twitch**. По умолчанию панель скрыта,
  её состояние запоминается, а пока она закрыта, к Twitch ничего не запрашивается.
* Аватары грузятся лениво и кэшируются только в памяти; всё идёт через прокси из настроек.

Как это устроено (и ограничения): список берётся из **внутреннего GraphQL API Twitch** (`https://gql.twitch.tv/gql`,
которым пользуется сам twitch.tv) с вашим `auth-token` — официального способа прочитать подписки без регистрации
OAuth-приложения у Twitch нет. Запрос — обычный текст GraphQL (без хешей persisted-запросов), по 100 подписок на страницу,
пока не загрузятся все. Это *неофициальный* интерфейс, Twitch может изменить его в любой момент: тогда панель покажет
понятное сообщение (сначала пробуется облегчённый запрос «только каналы в эфире»), но не упадёт.
Токен отправляется только на `gql.twitch.tv` и никогда не пишется в журнал.

## Сборка

Нужно: CMake ≥ 3.21, компилятор C++17, **Qt ≥ 6.5** с модулем **Qt Multimedia** (бэкенд FFmpeg) и **Qt Linguist Tools**
(`lrelease`/`lupdate`, пакет `qt6-tools-dev` в Debian/Ubuntu; для переводов).
Рекомендуется Qt 6.8 LTS.

### Linux

```bash
# Debian 13 / Ubuntu 24.04+:
sudo apt install cmake ninja-build g++ qt6-base-dev qt6-multimedia-dev libqt6multimedia6 \
                 qt6-wayland qt6-translations-l10n qt6-tools-dev qt6-tools-dev-tools libgl-dev patchelf file
scripts/build-linux.sh                     # сборка + самотест + AppImage в dist/
NO_APPIMAGE=1 scripts/build-linux.sh       # только сборка (build-linux/TwitchMultiview)
QT_DIR=~/Qt/6.8.3/gcc_64 scripts/build-linux.sh   # Qt из онлайн-установщика/aqtinstall
```

AppImage собирается `linuxdeploy` + `linuxdeploy-plugin-qt` (скачиваются в `tools-cache/`) и содержит
Qt, плагины (xcb, wayland, multimedia/FFmpeg, TLS) и библиотеки FFmpeg. AppImage, собранный на
Debian 13, требует glibc ≥ 2.39 (Ubuntu 24.04+, Debian 13, Fedora 40+, Arch). Для старых
дистрибутивов собирайте на самом старом нужном (например, Ubuntu 22.04 + Qt из aqtinstall через `QT_DIR`).

Запуск: `chmod +x TwitchMultiview-*.AppImage && ./TwitchMultiview-*.AppImage`.

### Linux: полностью статический бинарник (без glibc и системных библиотек)

```bash
scripts/build-linux-static.sh              # Docker/Podman, если есть; иначе Alpine chroot через sudo
ENGINE=chroot scripts/build-linux-static.sh
```

Всё собирается внутри Alpine Linux 3.25 (musl) скриптом `scripts/static/alpine-build.sh`:
libXau, xcb-util*, libXrender/libXrandr, клиентская libpulse 17, минимальный FFmpeg 7.1 (H.264/HEVC/AAC,
MPEG-TS), Qt 6.8.5 статически (qtbase без OpenGL, xcb + wayland, OpenSSL; qtmultimedia с FFmpeg и
PulseAudio; qtwayland; переводы), затем само приложение с `-static`. Первый запуск — около часа на
8 ядрах, потом пересобирается только приложение. Кэш — `build-static/` (принадлежит root, удалять через sudo).
Результат: `dist/TwitchMultiview-<ver>-linux-x86_64-static.tar.gz` — один файл `TwitchMultiview` (~33 МБ,
`static-pie linked`, `ldd`: statically linked, ни одного `GLIBC_` символа).

Особенности статической сборки:
* **Видео рисуется на CPU** (`SoftwareVideoWidget`: QVideoSink → QImage → QPainter): статический musl-бинарник
  не может загрузить системный драйвер OpenGL/Vulkan. Декодирование тоже программное. В тестовой VM
  (8 vCPU Xeon, Xvfb) 4 потока 720p: ~155 % CPU (обычная сборка с QVideoWidget там же — ~178 %, т.к. GL тоже
  программный). На реальном железе AppImage/Windows-сборка с GPU-выводом и аппаратным декодированием
  экономнее — статическая сборка нужна для совместимости, а не скорости. Принудительно включить такой
  вывод в обычной сборке: `TMV_SOFTWARE_VIDEO=1`.
* Звук — через PulseAudio-протокол (работает и с PipeWire через pipewire-pulse). ALSA напрямую не поддерживается.
* Сертификаты HTTPS ищутся в типичных местах дистрибутивов (`/etc/ssl/certs/ca-certificates.crt`,
  `/etc/pki/tls/certs/ca-bundle.crt`, `/etc/ssl/cert.pem`, … или `SSL_CERT_FILE`).
* Если fontconfig не находит ни одного шрифта, используется встроенный DejaVu Sans.
* Платформы: X11 (xcb) и Wayland; для headless-установки есть `-platform offscreen`.
* Streamlink по-прежнему скачивается приложением (AppImage streamlink+ffmpeg, нужен glibc ≥ 2.28). На
  musl-дистрибутивах (Alpine) поставьте `streamlink` и `ffmpeg` пакетами и укажите путь в настройках.

Проверено: Debian 13 (хост), Ubuntu 20.04 (glibc 2.31, без шрифтов и Qt — установка Streamlink по HTTPS,
6 потоков), Alpine 3.25 (musl, системный streamlink, 3 потока).

### Windows (MSVC 2022 — рекомендуется, или MinGW)

1. Установите **Qt 6.8.x** онлайн-установщиком: компонент *MSVC 2022 64-bit* (или *MinGW 13.1 64-bit*)
   + *Additional Libraries → Qt Multimedia*. В *Developer and Designer Tools* — *CMake* и *Ninja*.
2. Для MSVC — **Visual Studio 2022** (или Build Tools) с нагрузкой «Разработка классических
   приложений на C++». Для MinGW — компонент *MinGW 13.1 64-bit* в Qt Tools.
3. В PowerShell из корня проекта:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64
# или
powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\mingw_64
```

Скрипт сам подключит окружение Visual Studio (vswhere + vcvars64) или MinGW из `C:\Qt\Tools`, соберёт
Release, прогонит самотест, вызовет `windeployqt`, докопирует DLL FFmpeg и (для MSVC) runtime
`msvcp140/vcruntime140` прямо в папку — VC++ Redistributable ставить не нужно. Результат:
`dist\TwitchMultiview-1.3.0-win64\` и `dist\TwitchMultiview-1.3.0-win64.zip` — переносимая папка,
запускается на любом Windows 10/11 x64 без установки Qt.

Статическая сборка под Windows (один exe): соберите Qt статически
(`configure -static -static-runtime -release -submodules qtbase,qtmultimedia -feature-ffmpeg -ffmpeg-dir … -ffmpeg-static`),
затем `cmake -DCMAKE_PREFIX_PATH=<static-qt>` — проект ничего специального не требует. Выигрыш
невелик: всё равно рядом будет скачанный Streamlink.

### Кросс-сборка Windows из Linux (необязательно)

`scripts/cross-windows-mingw.sh` — MinGW-w64 + Qt для Windows из aqtinstall + хостовый Qt той же версии,
собирает `dist/TwitchMultiview-<ver>-win64-mingw.zip` без windeployqt (см. комментарий в скрипте).

## HiDPI

Qt 6 масштабирует интерфейс автоматически (Windows: per-monitor DPI v2; Linux: Wayland/X11 scale).
Включена политика `PassThrough`, так что 150 % / 175 % на экране 2.8K не округляются до 200 %.
Видео рендерится в физическом разрешении. При необходимости масштаб можно задать вручную:
`QT_SCALE_FACTOR=1.25`.

## Аппаратное декодирование

Qt выбирает его сам. Если нужно принудительно (например, NVIDIA на Linux):
`QT_FFMPEG_DECODING_HW_DEVICE_TYPES=cuda,vaapi`. Для 9 потоков 1080p60 без аппаратного декодирования
нужен мощный CPU — для мультипросмотра разумно ставить качество 720p60 / 480p (по умолчанию 720p60).

## Структура кода

| Файл | Назначение |
|---|---|
| `src/main.cpp` | QApplication, тёмная тема, HiDPI, выбор языка, параметры командной строки |
| `src/I18n.*`, `translations/*.ts` | выбор и загрузка языка интерфейса (встроенные `.qm`), файлы переводов |
| `src/MainWindow.*` | окно, панель, меню, полноэкранный режим, звук-фокус, сохранение/восстановление |
| `src/StreamTile.*` | плитка: элементы управления, конвейер streamlink → ffmpeg → плеер, переподключение |
| `src/LiveStreamBuffer.*` | потокобезопасный QIODevice между процессом и QMediaPlayer |
| `src/LayoutManager.*` | расстановка плиток по раскладкам (без переподвешивания виджетов), обмен с главной |
| `src/SoftwareVideoWidget.*` | вывод видео без OpenGL (QVideoSink → QImage → QPainter) для статической сборки |
| `src/StreamlinkManager.*` | пути к streamlink/ffmpeg, сборка аргументов, нормализация канала/качества |
| `src/StreamlinkInstaller.*`, `src/InstallDialog.*` | скачивание/установка Streamlink с прогрессом |
| `src/SettingsDialog.*`, `src/AppSettings.*`, `src/ProxyConfig.*` | настройки и прокси |
| `src/ProcessGuard.*` | завершение дерева процессов (Job Object / process group) |
| `src/ZipExtractor.*`, `third_party/miniz` | распаковка zip без внешних зависимостей |
| `tests/selftest.cpp` | самотест: URL прокси, качество, выбор файла релиза, распаковка zip |

Командная строка: `--channels a,b,c`, `--layout 2x2|3x3|1x1|2x1|1x2|main-right|main-bottom|main-corner|auto`,
`--no-restore`, `--lang system|en|ru|…` (язык интерфейса на этот запуск), `--install-streamlink` (поставить/обновить Streamlink без окна),
`--print-command <канал>` (показать командную строку streamlink с текущими настройками).

## Переводы

Исходные строки в коде — английские, перевод на русский лежит в `translations/TwitchMultiview_ru.ts`
(Qt Linguist), `.qm` собираются CMake и встраиваются в программу (в том числе в статическую и Windows-сборки).
Как добавить язык, обновить перевод после изменения строк и проверить результат (`--lang xx`) —
в [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Лицензии

Код Twitch Multiview распространяется по лицензии [MIT](LICENSE). Лицензии используемых библиотек (Qt — LGPLv3,
FFmpeg — LGPL, miniz — MIT, Streamlink — BSD-2 и др.) и способы пересборки — в
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
