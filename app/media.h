#pragma once
#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Media {
inline QString tool(const QString &name) {
#ifdef Q_OS_WIN
    // Always use the binaries next to this installation, even when opened from Explorer.
    return QCoreApplication::applicationDirPath() + "/tools/" + name + ".exe";
#else
    return QStandardPaths::findExecutable(name);
#endif
}

inline void prepare(QProcess *worker) {
#ifdef Q_OS_WIN
    worker->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#else
    Q_UNUSED(worker)
#endif
}

inline QString config() {
#ifdef AKI_TEST
    const auto testDir = qEnvironmentVariable("AKI_TEST_CONFIG");
    if (!testDir.isEmpty())
        return QDir(testDir).filePath("player.ini");
#endif
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    return dir.filePath("aki-player/player.ini");
}
} // namespace Media
