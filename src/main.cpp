// img-dzk — fast native Wayland image & video viewer with Rune-inspired minimal UI.

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTimer>
#include <QUrl>
#include <clocale>

#include "backend.h"
#include "config.h"
#include "imageprovider.h"
#include "mpvvideoitem.h"
#include "singleinstance.h"
#include "theme.h"

int main(int argc, char *argv[]) {
    const bool offscreen = qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen"
                           || !qEnvironmentVariableIsEmpty("OMARCHY_LOOK_SCREENSHOT");
    if (!offscreen) {
        // libmpv's OpenGL render backend requires the Qt Quick scene graph to use OpenGL.
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    }

    QGuiApplication app(argc, argv);
    // libmpv requires LC_NUMERIC=C before mpv_create().
    std::setlocale(LC_NUMERIC, "C");

    app.setApplicationName("img-dzk");
    app.setApplicationVersion("0.3.0");
    app.setDesktopFileName("img-dzk");
    app.setWindowIcon(QIcon::fromTheme("img-dzk", QIcon(":/img-dzk.svg")));

    QQuickStyle::setStyle("Basic");

    QCommandLineParser parser;
    parser.setApplicationDescription("Fast native Wayland image and video viewer");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption newWindowOpt("new-window", "Open in a separate window instead of reusing the running instance");
    parser.addOption(newWindowOpt);
    parser.addPositionalArgument("paths", "Images, videos, or folders to open", "[paths...]");
    parser.process(app);

    QStringList initialPaths;
    for (const QString &arg : parser.positionalArguments()) {
        if (arg.startsWith("file://")) {
            initialPaths.append(QUrl(arg).toLocalFile());
        } else {
            initialPaths.append(QFileInfo(arg).absoluteFilePath());
        }
    }

    const bool useSingleInstance = !parser.isSet(newWindowOpt)
                                   && qEnvironmentVariableIsEmpty("OMARCHY_LOOK_SCREENSHOT");
    SingleInstance ipc;
    if (useSingleInstance && ipc.trySendToPrimary(initialPaths)) {
        return 0;
    }

    qmlRegisterType<MpvVideoItem>("ImgDzk", 1, 0, "MpvVideoItem");

    Theme theme;
    Config config;
    theme.setFontFamily(config.fontFamily());

    auto applyAppFont = [&app, &theme] {
        const QString family = theme.uiFont();
        if (family.isEmpty())
            return;
        const QFont current = app.font();
        if (current.family() == family
            && current.styleStrategy() == QFont::PreferAntialias
            && current.hintingPreference() == QFont::PreferNoHinting) {
            return;
        }
        QFont uiFont = current;
        uiFont.setFamily(family);
        uiFont.setStyleStrategy(QFont::PreferAntialias);
        uiFont.setHintingPreference(QFont::PreferNoHinting);
        app.setFont(uiFont);
    };
    applyAppFont();
    QObject::connect(&config, &Config::changed, &theme, [&theme, &config] {
        theme.setFontFamily(config.fontFamily());
    });
    QObject::connect(&theme, &Theme::changed, &app, applyAppFont);

    auto *mediaProvider = new MediaImageProvider();
    auto *thumbProvider = new ThumbImageProvider();
    Backend backend(&config, mediaProvider, thumbProvider);

    QQmlApplicationEngine engine;
    engine.addImageProvider("media", mediaProvider);
    engine.addImageProvider("thumb", thumbProvider);
    engine.addImageProvider("icon", new IconImageProvider());

    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("config", &config);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("tabsModel", backend.tabs());
    engine.rootContext()->setContextProperty("folderTree", backend.folderTree());
    engine.rootContext()->setContextProperty("metadata", backend.metadata());
    engine.rootContext()->setContextProperty("editor", backend.editor());

    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (useSingleInstance) {
        ipc.startServer();
        QObject::connect(&ipc, &SingleInstance::pathsReceived, &backend, [&backend, window](const QStringList &paths) {
            if (!paths.isEmpty())
                backend.openPaths(paths);
            if (window) {
                window->show();
                window->raise();
                window->requestActivate();
            }
        });
    }
    QObject::connect(&backend, &Backend::raiseWindowRequested, &app, [window] {
        if (window) {
            window->raise();
            window->requestActivate();
        }
    });

    if (!initialPaths.isEmpty()) {
        backend.openPaths(initialPaths);
    }

    // Offscreen screenshot harness used by `omarchy agent look app`.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [window, shot] {
            if (window)
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
