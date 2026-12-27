#include "exporter.h"
#include "media.h"
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTimer>
#include <cmath>

namespace {
QString availablePath(const QString &requested) {
    QFileInfo info(requested);
    if (!info.exists() && !info.isSymLink())
        return requested;
    const auto base = info.absolutePath() + "/" + info.completeBaseName();
    for (int n = 2; n < 10000; ++n) {
        const QString candidate = base + " (" + QString::number(n) + ")." + info.suffix();
        QFileInfo other(candidate);
        if (!other.exists() && !other.isSymLink())
            return candidate;
    }
    return {};
}

QString sizeLabel(const QString &path) {
    return QLocale().formattedDataSize(QFileInfo(path).size(), 1, QLocale::DataSizeTraditionalFormat);
}

QString encoderName(const QString &id) {
    if (id == "h264_nvenc")
        return "NVIDIA NVENC";
    if (id == "h264_qsv")
        return "Intel Quick Sync";
    if (id == "h264_amf")
        return "AMD AMF";
    return id == "prores_ks" ? "ProRes 422 · CPU" : "H.264 · CPU";
}

bool hardware(const QString &id) {
    return id.startsWith("h264_");
}
} // namespace

Exporter::Exporter(const QString &data, QObject *parent)
    : QObject(parent), root(data), prefs(Media::config(), QSettings::IniFormat) {
    Media::prepare(&process);
    connect(&process, &QProcess::readyReadStandardOutput, this, &Exporter::readProgress);
    connect(&process, &QProcess::readyReadStandardError, this, &Exporter::readErrors);
    connect(&process, &QProcess::finished, this, &Exporter::processDone);
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && busy()) {
            details = process.errorString();
            fail(tr("Could not start FFmpeg. Extract the complete Aki Player package."));
        }
    });
}

Exporter::~Exporter() {
    process.disconnect(this);
    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(4000);
    }
}

QVariantMap Exporter::describe(const QVariantMap &m, const QVariantMap &o) const {
    return ExportPlan(m, o).describe();
}

QUrl Exporter::suggested(const QVariantMap &m, const QVariantMap &o) const {
    const ExportPlan p(m, o);
    if (!p.error.isEmpty())
        return {};
    QString folder = prefs.value("exports/directory").toString();
#ifdef AKI_TEST
    if (qEnvironmentVariableIsSet("AKI_EXPORT_TEST_DIR"))
        folder = qEnvironmentVariable("AKI_EXPORT_TEST_DIR");
#endif
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
        if (folder.isEmpty())
            folder = QDir::homePath();
        folder += "/Aki Player";
    }
    QString name = QFileInfo(p.input).completeBaseName().left(92).trimmed();
    name.replace(QRegularExpression(R"([<>:"/\\|?*\x00-\x1f])"), "_");
    if (name.isEmpty())
        name = "Video";
    if (p.clip)
        name += QString(" - %1-%2ms").arg(qRound64(p.start * 1000)).arg(qRound64((p.start + p.duration) * 1000));
    name += QString(" - Aki %1x%2").arg(p.width).arg(p.height);
    if (p.interpolate)
        name += " " + QString::number(p.interpolate) + "fps";
    return QUrl::fromLocalFile(availablePath(QDir(folder).filePath(name + p.suffix())));
}

QString Exporter::displayPath(const QUrl &url) const {
    return QDir::toNativeSeparators(url.toLocalFile());
}

bool Exporter::start(const QVariantMap &m, const QVariantMap &o, const QUrl &target) {
    if (busy())
        return false;
    plan = ExportPlan(m, o);
    path.clear();
    details.clear();
    failure.clear();
    note.clear();
    engine.clear();
    progress = speed = 0.;
    remaining = -1.;
    cancelling = false;
    phase = "prepare";
    if (!plan.error.isEmpty()) {
        fail(plan.error);
        return false;
    }
    const auto input = QFileInfo(plan.input);
    if (!input.isAbsolute() || !input.isFile() || !input.isReadable()) {
        fail(tr("The source video is no longer available."));
        return false;
    }
    if (!target.isLocalFile() || !QFileInfo(target.toLocalFile()).isAbsolute()) {
        fail(tr("Choose a local folder for the video."));
        return false;
    }
    path = QDir::cleanPath(target.toLocalFile());
    if (!path.endsWith(plan.suffix(), Qt::CaseInsensitive))
        path += plan.suffix();
    const QFileInfo dest(path);
    if (dest.exists() || dest.isSymLink() || dest == input) {
        fail(tr("This file already exists. Choose a new name to keep both copies."));
        return false;
    }
    if (!QDir().mkpath(dest.absolutePath())) {
        fail(tr("Unable to create the destination folder. Choose a different location."));
        return false;
    }
    const QStorageInfo disk(dest.absolutePath());
    if (disk.isValid() && disk.isReady() && disk.bytesAvailable() >= 0 && disk.bytesAvailable() < 1024 * 1024) {
        fail(tr("The destination drive is full. Choose a different folder."));
        return false;
    }
    temp = std::make_unique<QTemporaryDir>(dest.absolutePath() + "/.aki-XXXXXX");
    if (!temp->isValid()) {
        details = temp->errorString();
        fail(tr("Cannot write to this folder. Choose another one."));
        return false;
    }
    candidates = plan.encoders();
    shader = plan.look == "anime" && !plan.cpu;
    if (plan.look == "anime" && !shader)
        note = tr("CPU mode uses Lanczos and edge sharpening instead of Anime4K.");
    chooseEncoder();
    return busy();
}

void Exporter::chooseEncoder() {
    codec = candidates.takeFirst();
    engine = encoderName(codec);
    if (hardware(codec)) {
        phase = "prepare";
        launch("ffmpeg", plan.probeArguments(codec), 12000);
    } else {
        render();
    }
}

void Exporter::launch(const QString &program, const QStringList &arguments, int timeout) {
    report.clear();
    errors.clear();
    const int ticket = ++attempt;
    process.setWorkingDirectory(QFileInfo(root + "/assets/shaders").isDir() ?
                                    root + "/assets/shaders" : QCoreApplication::applicationDirPath());
    if (qEnvironmentVariableIsSet("AKI_TRACE"))
        qInfo().noquote() << "Aki export" << program << arguments;
    process.start(Media::tool(program), arguments);
    if (timeout > 0) {
        QTimer::singleShot(timeout, this, [this, ticket] {
            if (attempt == ticket && process.state() != QProcess::NotRunning)
                process.kill();
        });
    }
    emit changed();
}

void Exporter::render() {
    phase = "render";
    progress = speed = 0.;
    remaining = -1.;
    engine = encoderName(codec);
    if (shader)
        engine += " · Anime4K";
    intermediate = temp->filePath("video-" + QString::number(attempt) + plan.suffix());
    launch("ffmpeg", plan.arguments(codec, shader, intermediate));
}

void Exporter::readProgress() {
    report += process.readAllStandardOutput();
    if (phase != "render")
        return;
    qsizetype i;
    while ((i = report.indexOf('\n')) >= 0) {
        const auto line = report.first(i).trimmed();
        report.remove(0, i + 1);
        if (line.startsWith("out_time_us=") && plan.duration > 0)
            progress = qBound(progress, line.mid(12).toDouble() / 1000000. / plan.duration, .999);
        if (line.startsWith("speed=")) {
            const double rate = line.mid(6).chopped(1).toDouble();
            if (std::isfinite(rate) && rate > 0)
                speed = rate;
        }
        if (line.startsWith("progress=")) {
            remaining = speed > 0 && plan.duration > 0 ? (1. - progress) * plan.duration / speed : -1.;
            emit changed();
        }
    }
}

void Exporter::readErrors() {
    errors += process.readAllStandardError();
    if (errors.size() > 16384)
        errors = errors.right(16384);
}

void Exporter::verify() {
    phase = "verify";
    progress = .999;
    remaining = 0.;
    launch("ffprobe", {"-v", "error", "-protocol_whitelist", "file", "-show_entries",
                       "stream=codec_type,width,height,duration,nb_frames:format=duration",
                       "-of", "json", "-i", intermediate}, 30000);
}

void Exporter::processDone(int code, QProcess::ExitStatus exit) {
    readProgress();
    readErrors();
    if (cancelling) {
        finish("cancelled");
        return;
    }
    const bool ok = code == 0 && exit == QProcess::NormalExit;
    if (!ok && qEnvironmentVariableIsSet("AKI_TRACE"))
        qInfo().noquote() << QString::fromUtf8(errors).left(1200);
    if (phase == "prepare") {
        if (ok)
            render();
        else
            chooseEncoder();
        return;
    }
    if (phase == "render" && ok) {
        verify();
        return;
    }
    if (phase == "verify" && ok) {
        const auto json = QJsonDocument::fromJson(report).object();
        double actual = json["format"].toObject()["duration"].toString().toDouble();
        bool video = false, audio = false;
        for (auto item : json["streams"].toArray()) {
            auto track = item.toObject();
            if (track["codec_type"].toString() == "audio")
                audio = true;
            if (track["codec_type"].toString() != "video")
                continue;
            const auto time = track["duration"].toString().toDouble();
            if (time > 0)
                actual = time;
            video = track["width"].toInt() == plan.width && track["height"].toInt() == plan.height;
        }
        // Keep short VFR/one-frame clips, but reject empty or obviously truncated encodes.
        const auto tolerance = std::max(.25, 2. / std::max(1., plan.fps));
        const bool timeOk = actual > 0 && (plan.clip ? std::abs(actual - plan.duration) < tolerance :
            !(plan.videoDuration > 0) || actual + std::max(tolerance, 1.) >= plan.videoDuration);
        if (video && timeOk && (audio || plan.audioIndex < 0 || plan.format == "mkv")) {
            publish();
            return;
        }
        details = tr("Check the range and the selected audio track.");
        fail(tr("The exported file failed verification. The original is unchanged."));
        return;
    }
    const auto reason = QString::fromUtf8(errors).trimmed();
    if (reason.contains("No space left", Qt::CaseInsensitive) ||
        reason.contains("Disk full", Qt::CaseInsensitive)) {
        fail(tr("The destination drive is full. Choose a different folder."));
        return;
    }
    if (phase == "render" && (shader || hardware(codec))) {
        // Retry with another pipeline only for an encoding failure. Never write over the original.
        if (QFileInfo::exists(intermediate))
            QFile::remove(intermediate);
        if (shader && (!hardware(codec) || reason.contains("vulkan", Qt::CaseInsensitive) ||
                       reason.contains("libplacebo", Qt::CaseInsensitive) ||
                       reason.contains("shader", Qt::CaseInsensitive))) {
            shader = false;
            note = tr("Anime4K could not start. Using Lanczos with edge sharpening.");
        } else {
            codec = "libx264";
            note = tr("Hardware encoding failed. Retrying on the CPU.");
        }
        render();
        return;
    }
    details = reason.left(900);
    fail(phase == "verify" ? tr("Could not verify the exported video.") :
         plan.format == "mkv" ? tr("Unable to save all tracks in MKV. Try MP4 with one audio track.") :
         tr("Export failed. Check the source, free space and destination folder."));
}

void Exporter::publish() {
    // A different program may have created the requested filename while we were encoding.
    const auto name = availablePath(path);
    if (name.isEmpty() || !QFile::rename(intermediate, name)) {
        // Retain a successfully encoded file if promotion fails (e.g. transient locking).
        temp->setAutoRemove(false);
        path = intermediate;
        note = tr("The video is ready in a temporary subfolder. Move it to your preferred folder.");
    } else {
        path = name;
    }
    auto files = prefs.value("exports/files").toStringList();
    files.removeAll(path);
    files.prepend(path);
    prefs.setValue("exports/files", files.mid(0, 20));
    prefs.setValue("exports/directory", QFileInfo(path).absolutePath());
    prefs.sync();
    progress = 1.;
    finish("done");
    emit recentChanged();
}

void Exporter::fail(const QString &message) {
    failure = message;
    finish("failed");
}

void Exporter::finish(const QString &state) {
    phase = state;
    temp.reset();
    emit changed();
    emit finished();
}

void Exporter::cancel() {
    if (!busy() || cancelling)
        return;
    cancelling = true;
    if (process.state() != QProcess::NotRunning)
        process.kill();
    else
        finish("cancelled");
}

QString Exporter::fileSize() const {
    return phase == "done" ? sizeLabel(path) : QString();
}

QVariantList Exporter::recent() const {
    QVariantList list;
    for (const auto &name : prefs.value("exports/files").toStringList()) {
        QFileInfo info(name);
        if (info.isFile())
            list.append(QVariantMap{{"name", info.fileName()}, {"url", QUrl::fromLocalFile(name)},
                                    {"path", QDir::toNativeSeparators(name)}, {"size", sizeLabel(name)}});
    }
    return list;
}

void Exporter::forgetHistory() {
    prefs.remove("exports/files");
    prefs.sync();
    emit recentChanged();
}

bool Exporter::reveal(const QUrl &url) const {
    if (!url.isLocalFile())
        return false;
    QFileInfo target(url.toLocalFile());
    if (!target.isFile())
        return false;
#ifdef Q_OS_WIN
    wchar_t buffer[MAX_PATH + 1]{};
    const UINT length = GetWindowsDirectoryW(buffer, MAX_PATH);
    if (length && length < MAX_PATH &&
        QProcess::startDetached(QString::fromWCharArray(buffer) + "/explorer.exe",
                                {"/select,", QDir::toNativeSeparators(target.absoluteFilePath())}))
        return true;
#endif
    return QDesktopServices::openUrl(QUrl::fromLocalFile(target.absolutePath()));
}
