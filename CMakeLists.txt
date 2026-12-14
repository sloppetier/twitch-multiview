cmake_minimum_required(VERSION 3.21)

project(TwitchMultiview VERSION 1.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(TMV_BUILD_TESTS "Build small self-tests (zip extraction, proxy url)" ON)
option(TMV_STATIC "Fully static Linux build against a static Qt (see scripts/build-linux-static.sh)" OFF)
# UI translations: every language <code> listed here needs translations/TwitchMultiview_<code>.ts
# (English is the source language of the code and needs no file). See docs/TRANSLATING.md.
set(TMV_LANGUAGES ru)
set(TMV_QT_TRANSLATIONS_DIR "" CACHE PATH "Directory with Qt's own qtbase_<lang>.qm files to embed (auto-detected if empty)")
set(TMV_FALLBACK_FONT "" CACHE FILEPATH "Embed this .ttf as a fallback font (used when the system has no fonts)")

if(TMV_STATIC)
    # resolve every dependency of the static Qt to .a archives, never to .so
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a)
    set(CMAKE_LINK_SEARCH_START_STATIC ON)
    set(CMAKE_LINK_SEARCH_END_STATIC ON)   # no trailing -Wl,-Bdynamic
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Multimedia MultimediaWidgets LinguistTools)

# Small bundled zip reader (used on Windows to unpack the portable Streamlink build;
# compiled on every platform so it is tested everywhere).
add_library(miniz STATIC third_party/miniz/miniz.c)
target_include_directories(miniz PUBLIC third_party/miniz)
target_compile_definitions(miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
set_target_properties(miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(miniz PRIVATE -w)
elseif(MSVC)
    target_compile_options(miniz PRIVATE /w)
endif()

set(TMV_CORE_SOURCES
    src/AppPaths.cpp        src/AppPaths.h
    src/ProxyConfig.cpp     src/ProxyConfig.h
    src/AppSettings.cpp     src/AppSettings.h
    src/ZipExtractor.cpp    src/ZipExtractor.h
    src/ProcessGuard.cpp    src/ProcessGuard.h
    src/I18n.cpp            src/I18n.h
    src/TwitchAuth.cpp      src/TwitchAuth.h
    src/TwitchFollows.cpp   src/TwitchFollows.h
    src/UpdateCore.cpp      src/UpdateCore.h
    src/Updater.cpp         src/Updater.h
    src/StreamlinkManager.cpp   src/StreamlinkManager.h
    src/StreamlinkInstaller.cpp src/StreamlinkInstaller.h
)

set(TMV_SOURCES
    src/main.cpp
    src/MainWindow.cpp          src/MainWindow.h
    src/StreamTile.cpp          src/StreamTile.h
    src/LiveStreamBuffer.cpp    src/LiveStreamBuffer.h
    src/LayoutManager.cpp       src/LayoutManager.h
    src/InstallDialog.cpp       src/InstallDialog.h
    src/SettingsDialog.cpp      src/SettingsDialog.h
    src/FollowedPanel.cpp       src/FollowedPanel.h
    src/UpdateDialog.cpp        src/UpdateDialog.h
    src/SoftwareVideoWidget.cpp src/SoftwareVideoWidget.h
    resources/resources.qrc
)

add_library(tmv_core STATIC ${TMV_CORE_SOURCES})
target_compile_definitions(tmv_core PUBLIC TMV_VERSION="${PROJECT_VERSION}")
target_link_libraries(tmv_core PUBLIC Qt6::Core Qt6::Network miniz)
target_include_directories(tmv_core PUBLIC src)
if(WIN32)
    target_link_libraries(tmv_core PUBLIC crypt32)   # DPAPI for the stored Twitch token
endif()

qt_add_executable(TwitchMultiview WIN32 ${TMV_SOURCES})
target_link_libraries(TwitchMultiview PRIVATE tmv_core
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets)

if(WIN32)
    target_sources(TwitchMultiview PRIVATE resources/app.rc)
endif()

# --- translations ------------------------------------------------------------
set(TMV_TS_FILES)
foreach(lang IN LISTS TMV_LANGUAGES)
    list(APPEND TMV_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/translations/TwitchMultiview_${lang}.ts)
endforeach()
# lrelease -> :/i18n/TwitchMultiview_<lang>.qm inside the executable;
# `cmake --build <dir> --target update_translations` refreshes the .ts files (lupdate).
qt_add_translations(TwitchMultiview
    TS_FILES ${TMV_TS_FILES}
    SOURCE_TARGETS TwitchMultiview tmv_core
    RESOURCE_PREFIX /i18n
    INCLUDE_DIRECTORIES src)

# Qt's own strings (standard buttons, file dialog): embed qtbase_<lang>.qm so the binary
# stays self-contained. Missing files are skipped; the app also looks next to the exe.
if(NOT TMV_QT_TRANSLATIONS_DIR)
    foreach(cand "${QT6_INSTALL_PREFIX}/translations" "${QT6_INSTALL_PREFIX}/share/qt6/translations"
                 "/usr/share/qt6/translations" "/usr/share/qt/translations")
        if(EXISTS "${cand}")
            set(TMV_QT_TRANSLATIONS_DIR "${cand}")
            break()
        endif()
    endforeach()
endif()
set(_tmv_qtbase_qm)
foreach(lang IN LISTS TMV_LANGUAGES)
    if(TMV_QT_TRANSLATIONS_DIR AND EXISTS "${TMV_QT_TRANSLATIONS_DIR}/qtbase_${lang}.qm")
        list(APPEND _tmv_qtbase_qm "${TMV_QT_TRANSLATIONS_DIR}/qtbase_${lang}.qm")
        set_source_files_properties("${TMV_QT_TRANSLATIONS_DIR}/qtbase_${lang}.qm"
            PROPERTIES QT_RESOURCE_ALIAS qtbase_${lang}.qm)
    else()
        message(STATUS "qtbase_${lang}.qm not found: Qt's own strings stay English unless it is next to the exe")
    endif()
endforeach()
if(_tmv_qtbase_qm)
    qt_add_resources(TwitchMultiview tmv_qt_translations PREFIX /translations FILES ${_tmv_qtbase_qm})
endif()
if(TMV_FALLBACK_FONT)
    set_source_files_properties("${TMV_FALLBACK_FONT}" PROPERTIES QT_RESOURCE_ALIAS fallback.ttf)
    qt_add_resources(TwitchMultiview tmv_fallback_font PREFIX /fonts FILES "${TMV_FALLBACK_FONT}")
endif()

if(TMV_STATIC)
    # Static musl binary: no OpenGL/Vulkan (cannot dlopen system drivers), so video is
    # converted and painted on the CPU.
    target_compile_definitions(TwitchMultiview PRIVATE TMV_SOFTWARE_VIDEO_DEFAULT TMV_STATIC_BUILD)
    find_package(Qt6 COMPONENTS WaylandClient QUIET)
    set(_tmv_plugins Qt6::QXcbIntegrationPlugin Qt6::QWaylandIntegrationPlugin Qt6::QOffscreenIntegrationPlugin
        Qt6::QWaylandXdgShellIntegrationPlugin Qt6::QWaylandBradientDecorationPlugin
        Qt6::QFFmpegMediaPlugin Qt6::QTlsBackendOpenSSLPlugin Qt6::QJpegPlugin
        Qt6::QComposePlatformInputContextPlugin)
    set(_tmv_found)
    foreach(p IN LISTS _tmv_plugins)
        if(TARGET ${p})
            list(APPEND _tmv_found ${p})
        else()
            message(STATUS "static plugin not available: ${p}")
        endif()
    endforeach()
    qt_import_plugins(TwitchMultiview INCLUDE ${_tmv_found})
    # transitive dependencies of static system libraries that their CMake/pkg-config
    # files do not carry (e.g. fontconfig -> expat, freetype -> png/bz2/brotli)
    set(TMV_STATIC_EXTRA_LIBS "" CACHE STRING "Extra libraries for the static link")
    target_link_libraries(TwitchMultiview PRIVATE ${TMV_STATIC_EXTRA_LIBS})
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tmv_core PRIVATE -Wall -Wextra)
    target_compile_options(TwitchMultiview PRIVATE -Wall -Wextra)
elseif(MSVC)
    target_compile_options(tmv_core PRIVATE /W3 /utf-8)
    target_compile_options(TwitchMultiview PRIVATE /W3 /utf-8)
endif()

if(TMV_BUILD_TESTS)
    qt_add_executable(tmv_selftest tests/selftest.cpp)
    target_link_libraries(tmv_selftest PRIVATE tmv_core)
endif()

include(GNUInstallDirs)
install(TARGETS TwitchMultiview
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .)
if(UNIX AND NOT APPLE)
    install(FILES resources/twitch-multiview.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/icons/twitch-multiview.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()
