#include "awake.h"
#include "player.h"
#include "surface.h"
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <clocale>
#ifdef AKI_TEST
void runTests(QQuickWindow *, Player *);
#endif

int main(int argc, char **argv) {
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
    parser.addPositionalArgument("file", "Local video to open", "[file]");
    parser.process(app);
    QString lang = parser.value("lang");
    if (lang == "system")
        lang = QLocale::system().language() == QLocale::Russian ? "ru" : "en";
    if (lang != "en" && lang != "ru")
        parser.showHelp(2);
    QLocale::setDefault(QLocale(lang));
    std::setlocale(LC_NUMERIC, "C");
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle("Basic");
    const QString root = QDir::cleanPath(app.applicationDirPath() + "/../" + AKI_DATA_DIR);
    QTranslator translator;
    if (lang == "ru" && translator.load(root + "/aki_ru.qm"))
        app.installTranslator(&translator);
    app.setWindowIcon(QIcon(root + "/assets/aki.svg"));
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
    qunsetenv("MPV_HOME");
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/gl");
    Player player(root);
    Surface::backend = &player;
    QQmlApplicationEngine engine;
    qmlRegisterType<Surface>("Aki", 1, 0, "VideoSurface");
    engine.rootContext()->setContextProperty("player", &player);
    engine.rootContext()->setContextProperty("assetDir",
                                             QUrl::fromLocalFile(root + "/assets/").toString());
    engine.load(QUrl::fromLocalFile(root + "/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 2;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 3;
    window->installEventFilter(&player);
    if (app.platformName().startsWith("wayland") || app.platformName() == "xcb")
        new PlaybackAwake(window, &player);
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
