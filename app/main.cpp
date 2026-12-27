#include "awake.h"
#include "player.h"
#include "exporter.h"
#include "media.h"
#include "surface.h"
#include "software.h"
#include <QFontDatabase>
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <clocale>
#include <cstdio>
#ifdef AKI_TEST
void runTests(QQuickWindow *, Player *);
#endif

int main(int argc, char **argv) {
#if defined(AKI_TEST) && defined(Q_OS_WIN)
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &msg) {
        const auto line = msg.toUtf8();
        std::fwrite(line.constData(), 1, size_t(line.size()), stderr);
        std::fputc('\n', stderr);
        std::fflush(stderr);
    });
#endif
#ifdef Q_OS_WIN
    // Do not search the directory containing a movie for DLLs.
    SetDllDirectoryW(L"");
#endif
    qputenv("QSG_RHI_BACKEND", "opengl");
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    qputenv("QSG_RENDER_LOOP", "basic");
    qputenv("QT_QPA_UPDATE_IDLE_TIME", "0");
    qputenv("QSG_NO_VSYNC", "1");
    QApplication app(argc, argv);
    app.setApplicationName("aki-player");
    app.setDesktopFileName("io.github.myst1c77.AkiPlayer");
    app.setApplicationDisplayName("Aki Player");
    app.setApplicationVersion(AKI_VERSION);
    QCommandLineParser parser;
    parser.setApplicationDescription("Aki Player — local video playback with Anime4K");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"lang", "Interface language (en, ru, system)", "locale", "system"});
    parser.addOption({"software", "Use CPU rendering without OpenGL"});
    parser.addPositionalArgument("file", "Local video to open", "[file]");
    parser.process(app);
    QString lang = parser.value("lang");
    if (!parser.isSet("lang")) {
        const auto stored = QSettings(Media::config(), QSettings::IniFormat).value("language").toString();
        if (stored == "ru" || stored == "en")
            lang = stored;
    }
    if (lang == "system")
        lang = QLocale::system().language() == QLocale::Russian ? "ru" : "en";
    if (lang != "en" && lang != "ru")
        parser.showHelp(2);
    QLocale::setDefault(QLocale(lang));
    std::setlocale(LC_NUMERIC, "C");
    bool software = parser.isSet("software");
#ifdef Q_OS_WIN
    if (!software && !qEnvironmentVariableIsSet("AKI_FORCE_GL"))
        software = !canRenderOpenGL();
#endif
    if (software)
        QQuickWindow::setSceneGraphBackend("software");
    else
        QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle("Basic");
#ifdef Q_OS_WIN
    const QString root = app.applicationDirPath() + "/data";
    const QDir fonts(root + "/fonts");
    for (const auto &font : fonts.entryList({"*.ttf"}, QDir::Files))
        QFontDatabase::addApplicationFont(fonts.filePath(font));
#else
    const QString root = QDir::cleanPath(app.applicationDirPath() + "/../" + AKI_DATA_DIR);
#endif
    QTranslator translator;
    const bool russian = translator.load(root + "/aki_ru.qm");
    if (lang == "ru" && russian)
        app.installTranslator(&translator);
    app.setWindowIcon(QIcon(root + "/assets/aki.svg"));
#ifdef Q_OS_WIN
    qunsetenv("AKI_ENGINE");
#else
    const QString backend = qEnvironmentVariable(
        "AKI_MOTION_DIR", QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                              "/aki-player-linux/nvidia");
    if (QDir::isAbsolutePath(backend) && QFileInfo::exists(backend + "/motion.so")) {
        qputenv("PYTHONNOUSERSITE", "1");
        qputenv("PYTHONSAFEPATH", "1");
        qputenv("PYTHONDONTWRITEBYTECODE", "1");
        qputenv("PYTHONPATH", QFile::encodeName(backend + ":" + backend + "/libs"));
        qputenv("AKI_ENGINE", QFile::encodeName(backend));
        qunsetenv("PYTHONHOME");
    } else {
        qunsetenv("AKI_ENGINE");
    }
#endif
    qunsetenv("MPV_HOME");
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/gl");
    Player player(root, software);
    Exporter exporter(root);
    Surface::backend = &player;
    QQmlApplicationEngine engine;
    if (software)
        qmlRegisterType<SoftwareSurface>("Aki", 1, 0, "VideoSurface");
    else
        qmlRegisterType<Surface>("Aki", 1, 0, "VideoSurface");
    QObject::connect(&player, &Player::languageChanged, &engine, [&] {
        if (player.language() == "ru" && russian)
            app.installTranslator(&translator);
        else
            app.removeTranslator(&translator);
        engine.retranslate();
    });
    engine.rootContext()->setContextProperty("player", &player);
    engine.rootContext()->setContextProperty("exporter", &exporter);
    engine.rootContext()->setContextProperty("assetDir",
                                             QUrl::fromLocalFile(root + "/assets/").toString());
    engine.load(QUrl::fromLocalFile(root + "/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 2;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 3;
    window->installEventFilter(&player);
#ifdef Q_OS_WIN
    new PlaybackAwake(window, &player, &exporter);
#else
    if (app.platformName().startsWith("wayland") || app.platformName() == "xcb")
        new PlaybackAwake(window, &player);
#endif
    window->setPersistentGraphics(true);
    window->setPersistentSceneGraph(true);
    if (!parser.positionalArguments().isEmpty()) {
        QString arg = parser.positionalArguments().first();
        QUrl media =
            arg.startsWith("file:") ? QUrl(arg) : QUrl::fromLocalFile(QFileInfo(arg).absoluteFilePath());
        QTimer::singleShot(0, &player, [&player, media] { player.open(media); });
    }
#ifdef AKI_TEST
    runTests(window, &player);
#endif
    int outcome = app.exec();
    player.flush();
    window->close();
    return outcome;
}
