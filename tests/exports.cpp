// Real files and real encoders, no network, hardware or pre-existing media required.
#include "../app/exporter.h"
#include "../app/media.h"
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
void require(bool ok, const QString &msg) {
    if (!ok)
        throw std::runtime_error(msg.toStdString());
}

QByteArray run(const QString &tool, const QStringList &args) {
    QProcess proc;
    Media::prepare(&proc);
    proc.start(Media::tool(tool), QStringList{"-v", "error"} + args);
    require(proc.waitForStarted(8000), proc.errorString());
    require(proc.waitForFinished(45000), tool + " timed out");
    const auto errors = proc.readAllStandardError();
    require(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
            tool + " failed: " + QString::fromUtf8(errors));
    return proc.readAllStandardOutput();
}

QByteArray read(const QString &path) {
    QFile f(path);
    require(f.open(QIODevice::ReadOnly), "Cannot read test file");
    return f.readAll();
}

void write(const QString &path, const QByteArray &bytes) {
    QFile f(path);
    require(f.open(QIODevice::NewOnly | QIODevice::WriteOnly) && f.write(bytes) == bytes.size(),
            "Cannot create test file");
}

struct Result {
    QJsonObject video;
    QJsonArray audio, subtitles;
    explicit Result(const QString &file) {
        const auto output = run("ffprobe", {"-show_streams", "-of", "json", file});
        for (auto item : QJsonDocument::fromJson(output).object()["streams"].toArray()) {
            auto s = item.toObject();
            if (s["codec_type"] == "video")
                video = s;
            if (s["codec_type"] == "audio")
                audio.append(s);
            if (s["codec_type"] == "subtitle")
                subtitles.append(s);
        }
        require(!video.isEmpty(), "Missing video");
        run("ffmpeg", {"-xerror", "-nostdin", "-i", file, "-map", "0:v:0", "-map", "0:a?",
                       "-f", "null", "-"});
    }
};

void suite() {
    QTemporaryDir tmp;
    require(tmp.isValid(), "No temporary folder");
    qputenv("AKI_TEST_CONFIG", tmp.path().toUtf8());
    qputenv("AKI_EXPORT_TEST_DIR", tmp.path().toUtf8());
    const QString path = tmp.filePath(QString::fromUtf8("Кадр №1 & пример [24].mkv"));
    const QString sub = tmp.filePath("text.srt");
    write(sub, "1\n00:00:00,000 --> 00:00:02,000\nTest\n");
    run("ffmpeg", {"-nostdin", "-f", "lavfi", "-i", "testsrc2=s=320x180:r=24:d=2",
        "-f", "lavfi", "-i", "sine=frequency=340:duration=2",
        "-f", "lavfi", "-i", "sine=frequency=950:duration=2", "-i", sub,
        "-map", "0:v", "-map", "1:a", "-map", "2:a", "-map", "3:s",
        "-metadata:s:a:0", "language=jpn", "-metadata:s:a:1", "language=rus",
        "-c:v", "ffv1", "-c:a", "pcm_s16le", "-c:s", "srt", path});
    const auto original = read(path);
    QVariantMap media{{"path", path}, {"width", 320}, {"height", 180}, {"fps", 24.0},
                      {"duration", 2.0}, {"videoIndex", 0},
                      {"audio", QVariantList{QVariantMap{{"index", 1}}, QVariantMap{{"index", 2}}}}};
    const auto root = QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../" + AKI_DATA_DIR);
    Exporter exporter(root);
    const auto save = [&](const QString &name, const QVariantMap &source, const QVariantMap &options,
                          bool collide = false) {
        auto url = exporter.suggested(source, options);
        require(!url.isEmpty(), name + " invalid options");
        QEventLoop loop;
        QObject::connect(&exporter, &Exporter::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(60000, &loop, &QEventLoop::quit);
        require(exporter.start(source, options, url), name + " did not start");
        require(!exporter.start(source, options, url), "Started a second simultaneous job");
        if (collide)
            write(url.toLocalFile(), "keep");
        loop.exec();
        require(exporter.phase == "done" && exporter.progress == 1.,
                name + " " + exporter.failure + " " + exporter.details);
        if (collide)
            require(read(url.toLocalFile()) == "keep" && exporter.file() != url, "Overwrote a new file");
        std::printf("PASS %s (%s) %s\n", name.toUtf8().constData(), exporter.engine.toUtf8().constData(),
                    exporter.note.toUtf8().constData());
        std::fflush(stdout);
        return Result(exporter.path);
    };
    const QVariantMap clip{{"clip", true}, {"fromSec", .25}, {"toSec", 1.25}, {"cpu", true},
                           {"audio", 2}, {"fps", 60}};
    const auto mp4 = save("MP4 60fps range + collision", media, clip, true);
    require(mp4.video["codec_name"] == "h264" && mp4.video["nb_frames"].toString().toInt() == 60 &&
            mp4.audio.size() == 1 && mp4.audio.first().toObject()["codec_name"] == "aac", "MP4 contents");
    const auto pcm = run("ffmpeg", {"-i", exporter.path, "-ac", "1", "-ar", "8000",
                                    "-f", "s16le", "pipe:1"});
    int crossings = 0;
    for (int i = 3; i < pcm.size(); i += 2)
        crossings += (pcm[i] < 0 && pcm[i - 2] >= 0);
    require(std::abs(crossings - 950) < 15, "Incorrect soundtrack or length");
    auto options = clip;
    options["format"] = "mov";
    options["fps"] = 0;
    const auto mov = save("MOV ProRes 422", media, options);
    require(mov.video["codec_name"] == "prores" && mov.video["pix_fmt"] == "yuv422p10le" &&
            mov.video["nb_frames"].toString().toInt() == 24 &&
            mov.audio.first().toObject()["codec_name"] == "pcm_s16le", "MOV contents");
    const auto mkv = save("MKV full tracks", media, {{"format", "mkv"}, {"cpu", true}});
    require(mkv.audio.size() == 2 && mkv.subtitles.size() == 1, "Missing MKV tracks");
    require(!exporter.start(media, {{"format", "mkv"}}, QUrl::fromLocalFile(path)), "Overwrote source");
    const auto cancelled = QUrl::fromLocalFile(tmp.filePath("cancel.mp4"));
    require(exporter.start(media, clip, cancelled), "Cancellation fixture did not start");
    {
        QEventLoop loop;
        QObject::connect(&exporter, &Exporter::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        exporter.cancel();
        if (exporter.busy())
            loop.exec();
        require(exporter.phase == "cancelled" && !QFile::exists(cancelled.toLocalFile()), "Cancellation");
    }
    options = clip;
    options["toSec"] = .50;
    options["audio"] = -1;
    options["scale"] = 2160;
    options["fps"] = 0;
    const auto uhd = save("4K silent", media, options);
    require(uhd.video["width"].toInt() == 3840 && uhd.video["height"].toInt() == 2160 &&
            uhd.audio.isEmpty(), "4K dimensions/audio");
    const auto upright = tmp.filePath("upright.mp4");
    const auto rotated = tmp.filePath("rotate.mp4");
    run("ffmpeg", {"-i", path, "-map", "0:v", "-c:v", "libx264", "-an", upright});
    run("ffmpeg", {"-i", upright, "-c", "copy", "-metadata:s:v:0", "rotate=90", rotated});
    auto phone = media;
    phone["path"] = rotated;
    phone["width"] = 180;
    phone["height"] = 320;
    phone["audio"] = QVariantList{};
    options["scale"] = 1080;
    const auto vertical = save("Rotated silent phone clip", phone, options);
    require(vertical.video["width"].toInt() == 1080 && vertical.video["height"].toInt() == 1920 &&
            vertical.audio.isEmpty(), "Portrait dimensions");
    const auto single = save("Single frame at the end", media,
        {{"clip", true}, {"fromSec", 47. / 24}, {"toSec", 2.}, {"audio", -1}, {"cpu", true}});
    require(single.video["nb_frames"].toString().toInt() == 1, "Last frame missing");
    auto hdr = media;
    hdr["hdr"] = true;
    for (const auto &trc : {"smpte2084", "arib-std-b67"}) {
        const auto highDepth = tmp.filePath(QString(trc) + ".mkv");
        run("ffmpeg", {"-i", path, "-map", "0:v", "-map", "0:a", "-c:v", "ffv1",
                        "-pix_fmt", "yuv420p10le", "-color_trc", trc, "-c:a", "copy", highDepth});
        hdr["path"] = highDepth;
        hdr["transfer"] = trc;
        auto test = save(QString("HDR to SDR ") + trc, hdr, clip);
        require(test.video["color_transfer"] == "bt709" && test.video["color_space"] == "bt709",
                "HDR output metadata");
    }
    options["fps"] = 120;
    options["cpu"] = false;
    options["look"] = "anime";
    const auto autoMode = save("Auto encoder and Anime4K fallback", media, options);
    require(autoMode.video["nb_frames"].toString().toInt() == 30, "120fps clip duration");
    options["fromSec"] = .65;
    require(!ExportPlan(media, options).error.isEmpty(), "Reversed range accepted");
    require(!ExportPlan(media, {{"audio", 9}}).error.isEmpty(), "Missing audio track accepted");
    require(!ExportPlan(media, {{"format", "other"}}).error.isEmpty(), "Bad format accepted");
    require(read(path) == original, "Modified input");
    require(!exporter.recent().isEmpty(), "Missing history");
    const auto last = exporter.path;
    exporter.forgetHistory();
    require(exporter.recent().isEmpty() && QFile::exists(last), "Cleared files with history");
    std::puts("PASS validation, history and source integrity");
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    try {
        suite();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL %s\n", e.what());
        return 1;
    }
}
