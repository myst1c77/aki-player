#include "player.h"
#include "media.h"
#include <QDropEvent>
#include <algorithm>
#include <cmath>

static QVariant fromNode(const mpv_node &n) {
    if (n.format == MPV_FORMAT_FLAG)
        return n.u.flag != 0;
    if (n.format == MPV_FORMAT_INT64)
        return qlonglong(n.u.int64);
    if (n.format == MPV_FORMAT_DOUBLE)
        return n.u.double_;
    if (n.format == MPV_FORMAT_STRING)
        return QString::fromUtf8(n.u.string);
    if (n.format == MPV_FORMAT_NODE_ARRAY) {
        QVariantList l;
        auto a = n.u.list;
        for (int i = 0; i < a->num; ++i)
            l.append(fromNode(a->values[i]));
        return l;
    }
    if (n.format == MPV_FORMAT_NODE_MAP) {
        QVariantMap m;
        auto a = n.u.list;
        for (int i = 0; i < a->num; ++i)
            m.insert(a->keys[i], fromNode(a->values[i]));
        return m;
    }
    return {};
}
static double rateField(QString value) {
    auto parts = value.split('/');
    auto den = parts.size() == 2 ? parts.at(1).toDouble() : 1.;
    return den > 0 ? parts.first().toDouble() / den : 0.;
}
Player::Player(const QString &dir, bool cpu, QObject *parent)
    : QObject(parent), software(cpu), root(dir), prefs(Media::config(), QSettings::IniFormat),
      backend(qEnvironmentVariable("AKI_ENGINE")) {
    handle = mpv_create();
    if (!handle)
        qFatal("mpv_create failed");
    auto opt = [&](const char *name, const QString &value) {
        int res = mpv_set_option_string(handle, name, value.toUtf8().constData());
        if (res < 0)
            qWarning() << "MPV option" << name << mpv_error_string(res);
    };
    volume = std::clamp(prefs.value("volume", 70).toDouble(), 0., 100.);
    opt("config", "no");
    opt("load-scripts", "no");
    opt("osc", "no");
    opt("input-default-bindings", "no");
    opt("input-vo-keyboard", "no");
    opt("input-terminal", "no");
    opt("ytdl", "no");
    opt("vo", "libmpv");
#ifdef Q_OS_WIN
    opt("hwdec", software ? "no" : "d3d11va-copy");
#else
    opt("hwdec", "no");
#endif
    opt("volume", QString::number(volume));
    opt("volume-max", "100");
    opt("keep-open", "yes");
    opt("idle", "yes");
    opt("osd-level", "0");
    opt("save-position-on-quit", "no");
    opt("resume-playback", "no");
    const bool ru = QLocale().language() == QLocale::Russian;
    opt("slang", ru ? "ru,rus,en,eng" : "en,eng,ru,rus");
    opt("alang", ru ? "ru,rus,ja,jpn,en,eng" : "ja,jpn,en,eng");
    opt("sub-auto", "exact");
    opt("audio-file-auto", "no");
#ifdef Q_OS_WIN
    opt("sub-font", "Segoe UI");
#else
    opt("sub-font", "Inter");
#endif
    opt("sub-font-size", "42");
    opt("sub-border-size", "2");
    opt("sub-shadow-offset", "1");
    opt("video-sync", "audio");
    opt("framedrop", "vo");
    opt("vd-lavc-threads", "4");
    opt("scale", "spline36");
    opt("dscale", "mitchell");
    opt("correct-downscaling", "yes");
    opt("dither-depth", "auto");
    opt("interpolation", "no");
    opt("opengl-pbo", "yes");
    opt("cache", "auto");
    opt("network-timeout", "3");
    opt("demuxer-lavf-o", "protocol_whitelist=file");
    opt("gpu-shader-cache-dir", QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/gl");
    opt("log-file", "");
#ifdef AKI_TEST
    if (qEnvironmentVariableIsSet("AKI_NULL_AUDIO"))
        opt("ao", "null");
#endif
    if (mpv_initialize(handle) < 0)
        qFatal("mpv_initialize failed");
    mpv_request_log_messages(handle, qEnvironmentVariableIsSet("AKI_TRACE") ? "info" : "warn");
    mpv_set_wakeup_callback(
        handle,
        [](void *ctx) {
            auto self = static_cast<Player *>(ctx);
            if (!self->scheduled.exchange(true))
                QMetaObject::invokeMethod(self, &Player::events, Qt::QueuedConnection);
        },
        this);
    for (const char *key : {"time-pos", "duration", "pause", "volume", "mute", "eof-reached", "aid",
                            "sid", "track-list", "chapter-list", "avsync", "frame-drop-count",
                            "decoder-frame-drop-count", "estimated-vf-fps", "video-params"})
        mpv_observe_property(handle, 0, key, MPV_FORMAT_NODE);
    if (!backend.isEmpty() && QFileInfo::exists(backend + "/kernels.ptx") &&
        QFileInfo::exists(backend + "/motion.vpy")) {
        motion.setFileName(backend + "/motion.so");
        counters = reinterpret_cast<CounterFn>(motion.resolve("aki_stats"));
    }
    connect(&statTimer, &QTimer::timeout, this, &Player::collect);
    statTimer.setInterval(1000);
    seekTimeout.setSingleShot(true);
    connect(&seekTimeout, &QTimer::timeout, this, &Player::syncPosition);
}
Player::~Player() {
    flush();
    for (auto p : {probe, poster})
        if (p && p->state() != QProcess::NotRunning) {
            p->disconnect(this);
            p->kill();
            p->waitForFinished(600);
        }
    if (handle) {
        mpv_set_wakeup_callback(handle, nullptr, nullptr);
        mpv_terminate_destroy(handle);
    }
}
bool Player::eventFilter(QObject *obj, QEvent *event) {
    if (event->type() == QEvent::Drop)
        forcePrompt = static_cast<QDropEvent *>(event)->modifiers().testFlag(Qt::ShiftModifier);
    return QObject::eventFilter(obj, event);
}
void Player::flush() {
    prefs.setValue("volume", int(std::round(volume)));
    prefs.sync();
}
QVariantMap Player::clean(const QVariantMap &o) {
    int f = o.value("fps", 60).toInt(), s = o.value("scale", 1440).toInt();
    QString engine = o.value("engine", "auto").toString();
    if (f != 0 && f != 48 && f != 60 && f != 120)
        f = 60;
    if (s != 0 && s != 1440 && s != 2160)
        s = 1440;
    if (engine != "blend" && engine != "flow" && engine != "rife")
        engine = "auto";
    return {{"fps", f}, {"scale", s}, {"engine", engine}, {"skip", o.value("skip", false).toBool()}};
}
QVariantMap Player::defaults() const {
    auto m = clean(QJsonDocument::fromJson(prefs.value("profile").toByteArray()).toVariant().toMap());
    if (software) {
        m["scale"] = 0;
        if (!prefs.contains("profile"))
            m["fps"] = 0;
    }
    m.insert("saved", prefs.contains("profile"));
    return m;
}
void Player::persist(QVariantMap o) {
    prefs.setValue("profile", QJsonDocument::fromVariant(clean(o)).toJson(QJsonDocument::Compact));
    prefs.sync();
    if (prefs.status() != QSettings::NoError)
        emit notice(tr("Could not save your settings."));
    emit preferencesChanged();
}
void Player::clearDefaults() {
    prefs.remove("profile");
    prefs.sync();
    emit preferencesChanged();
}
QString Player::language() const {
    return QLocale().language() == QLocale::Russian ? "ru" : "en";
}
void Player::toggleLanguage() {
    if (active || probing)
        return;
    const bool ru = language() != "ru";
    QLocale::setDefault(QLocale(ru ? QLocale::Russian : QLocale::English));
    prefs.setValue("language", language());
    prefs.sync();
    set("slang", ru ? "ru,rus,en,eng" : "en,eng,ru,rus");
    set("alang", ru ? "ru,rus,ja,jpn,en,eng" : "ja,jpn,en,eng");
    emit languageChanged();
    if (prefs.status() != QSettings::NoError)
        emit notice(tr("Could not save your settings."));
}
QUrl Player::downloads() const {
    auto path = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return QUrl::fromLocalFile(QFileInfo(path).isDir() ? path : QDir::homePath());
}
QUrl Player::userFolder() const {
    if (!lastDirectory.isEmpty() && QFileInfo(lastDirectory).isDir())
        return QUrl::fromLocalFile(lastDirectory);
    return downloads();
}
bool Player::localFile(QUrl url) {
    return url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile();
}
void Player::discard() {
    ++job;
    for (auto p : {probe, poster})
        if (p)
            p->kill();
    probing = false;
    selection.clear();
    emit stateChanged();
    emit mediaChanged();
}
void Player::open(QUrl url) {
    if (!localFile(url) || !QFileInfo(url.toLocalFile()).isReadable()) {
        emit oops(tr("Choose a readable local video file."));
        return;
    }
    discard();
    int id = job;
    auto path = QFileInfo(url.toLocalFile()).absoluteFilePath();
    auto ext = QFileInfo(path).suffix().toLower();
    if (QStringList{"m3u8", "m3u", "pls", "cue", "sdp", "edl", "ffconcat", "url", "desktop"}.contains(
            ext)) {
        emit oops(tr("Choose a local video file. Playlists and links are unsupported."));
        return;
    }
    probing = true;
    emit stateChanged();
    auto p = new QProcess(this);
    probe = p;
    connect(p, &QProcess::finished, this, [this, p, path, id](int, QProcess::ExitStatus) {
        auto bytes = p->readAllStandardOutput();
        p->deleteLater();
        if (id == job)
            probed(path, bytes, id);
    });
    connect(p, &QProcess::errorOccurred, this, [this, p, id](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && id == job) {
            p->deleteLater();
            probing = false;
            emit stateChanged();
            emit oops(tr("ffprobe not found. Check your FFmpeg installation."));
        }
    });
    QTimer::singleShot(12500, p, [p]() {
        if (p->state() != QProcess::NotRunning)
            p->kill();
    });
    Media::prepare(p);
    p->start(Media::tool("ffprobe"), {"-v", "error", "-protocol_whitelist", "file", "-probesize", "15000000",
                         "-analyzeduration", "9000000", "-show_entries",
                         "stream=index,codec_type,codec_name,width,height,avg_frame_rate,r_frame_rate,"
                         "duration,sample_aspect_ratio,display_aspect_ratio,color_transfer,color_space,"
                         "color_primaries:stream_disposition=attached_pic,default:stream_tags=language,title:"
                         "stream_side_data=rotation:format=duration",
                         "-of", "json", "-i", path});
}
void Player::probed(const QString &path, const QByteArray &data, int ticket) {
    auto obj = QJsonDocument::fromJson(data).object();
    QJsonObject stream;
    QVariantList audio;
    for (const auto &s : obj["streams"].toArray()) {
        auto entry = s.toObject();
        if (entry["codec_type"].toString() == "audio") {
            const auto tags = entry["tags"].toObject();
            audio.append(QVariantMap{{"index", entry["index"].toInt()},
                                     {"name", tags["title"].toString().simplified().left(160)},
                                     {"lang", tags["language"].toString()},
                                     {"codec", entry["codec_name"].toString().toUpper()},
                                     {"preferred", entry["disposition"].toObject()["default"].toInt() != 0}});
        }
        if (stream.isEmpty() && entry["codec_type"].toString() == "video" && entry["width"].toInt() > 0 &&
            entry["height"].toInt() > 0 && !entry["disposition"].toObject()["attached_pic"].toInt()) {
            stream = entry;
        }
    }
    probing = false;
    emit stateChanged();
    if (stream.isEmpty()) {
        emit oops(tr("No playable video track found. Try another file."));
        return;
    }
    double duration = obj["format"].toObject()["duration"].toString().toDouble();
    if (!(duration > 0))
        duration = stream["duration"].toString().toDouble();
    if (!std::isfinite(duration) || duration < 0)
        duration = 0;
    const auto transfer = stream["color_transfer"].toString();
    double fps = rateField(stream["avg_frame_rate"].toString());
    const double nominal = rateField(stream["r_frame_rate"].toString());
    if (fps <= 0 || fps > 500)
        fps = nominal;
    if (!std::isfinite(fps) || fps > 500 || fps < .01)
        fps = 0;
    int w = stream["width"].toInt(), h = stream["height"].toInt();
    double ar = rateField(stream["display_aspect_ratio"].toString().replace(':', '/'));
    if (!std::isfinite(ar) || ar < .1 || ar > 10)
        ar = double(w) / h;
    for (const auto &item : stream["side_data_list"].toArray()) {
        if (std::abs(item.toObject()["rotation"].toInt()) % 180 == 90) {
            std::swap(w, h);
            ar = 1. / ar;
        }
    }
    lastDirectory = QFileInfo(path).absolutePath();
    selection = {{"path", path},         {"name", QFileInfo(path).fileName()},
                 {"width", w},           {"height", h},
                 {"ratio", ar},          {"fps", fps},
                 {"duration", duration}, {"videoDuration", stream["duration"].toString().toDouble()},
                 {"codec", stream["codec_name"].toString().toUpper()},
                 {"thumb", ""},          {"audio", audio},
                 {"videoIndex", stream["index"].toInt()},
                 {"hdr", transfer == "smpte2084" || transfer == "arib-std-b67"},
                 {"transfer", transfer}, {"colorSpace", stream["color_space"].toString()},
                 {"primaries", stream["color_primaries"].toString()}};
    emit mediaChanged();
    emit selected();
    if (!selection.isEmpty())
        snapshot(path, duration, ticket);
}
void Player::snapshot(const QString &path, double duration, int ticket) {
    auto p = new QProcess(this);
    poster = p;
    connect(p, &QProcess::finished, this, [this, p, ticket](int code, QProcess::ExitStatus) {
        p->deleteLater();
        if (code != 0 || ticket != job || selection.isEmpty())
            return;
        auto bytes = p->readAllStandardOutput();
        if (bytes.isEmpty())
            return;
        selection["thumb"] = QString::fromLatin1("data:image/jpeg;base64," + bytes.toBase64());
        emit mediaChanged();
    });
    QTimer::singleShot(8000, p, [p]() {
        if (p->state() != QProcess::NotRunning)
            p->kill();
    });
    Media::prepare(p);
    connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            p->deleteLater();
    });
    p->start(Media::tool("ffmpeg"), {"-loglevel",
                        "error",
                        "-nostdin",
                        "-ss",
                        QString::number(std::clamp(duration * .15, 0., 65.)),
                        "-protocol_whitelist",
                        "file",
                        "-threads",
                        "3",
                        "-i",
                        path,
                        "-map",
                        "0:V:0",
                        "-frames:v",
                        "1",
                        "-vf",
                        "scale=512:288:force_original_aspect_ratio=decrease",
                        "-c:v",
                        "mjpeg",
                        "-q:v",
                        "3",
                        "-f",
                        "image2pipe",
                        "pipe:1"});
}

void Player::set(const char *key, const QVariant &val) {
    if (val.typeId() == QMetaType::Bool) {
        int flag = val.toBool();
        mpv_set_property_async(handle, 0, key, MPV_FORMAT_FLAG, &flag);
    } else if (val.typeId() == QMetaType::Double || val.typeId() == QMetaType::Int) {
        double d = val.toDouble();
        mpv_set_property_async(handle, 0, key, MPV_FORMAT_DOUBLE, &d);
    } else {
        auto bytes = val.toString().toUtf8();
        char *c = bytes.data();
        mpv_set_property_async(handle, 0, key, MPV_FORMAT_STRING, &c);
    }
}
bool Player::command(const QStringList &args, uint64_t request) {
    QList<QByteArray> encoded;
    for (const auto &arg : args)
        encoded.push_back(arg.toUtf8());
    QList<const char *> ptrs;
    for (const auto &a : encoded)
        ptrs.push_back(a.constData());
    ptrs.push_back(nullptr);
    return mpv_command_async(handle, request, ptrs.data()) >= 0;
}
void Player::pause(bool p) {
    if (active)
        set("pause", p);
}
void Player::toggle() {
    if (!active)
        return;
    if (ended) {
        seek(0);
        pause(false);
    } else
        pause(!paused);
}
void Player::seek(double at) {
    if (!active || !ready || length <= 0 || !std::isfinite(at))
        return;
    at = std::clamp(at, 0., std::max(0., length - .04));
    if (!command({"seek", QString::number(at, 'f', 4), "absolute+exact"}, seekID + 1)) {
        syncPosition();
        return;
    }
    ++seekID;
    seekAccepted = false;
    // The next time-pos notification may still belong to the previous frame.
    // Publish the requested time now, including for consecutive relative skips.
    position = at;
    seekTimeout.start(3000);
    emit progress();
    if (ended)
        pause(false);
}
void Player::frameStep(int direction) {
    if (!active || !ready || !direction)
        return;
    pause(true);
    seekTimeout.stop();
    command({direction > 0 ? "frame-step" : "frame-back-step"});
}
void Player::syncPosition() {
    seekTimeout.stop();
    position = reportedTime;
    emit progress();
}
void Player::changeVolume(double n) {
    n = qBound(0., n, 100.);
    set("volume", n);
    if (muted && n > 0)
        set("mute", false);
}
void Player::toggleMute() {
    set("mute", !muted);
}
void Player::track(QString kind, int id) {
    if (kind == "audio" || kind == "sub") {
        set(kind == "audio" ? "aid" : "sid", id > 0 ? QString::number(id) : QString("no"));
    }
}
void Player::chapter(int offset) {
    command({"add", "chapter", QString::number(offset)});
}
void Player::subtitle(QUrl file) {
    if (!active || !localFile(file)) {
        emit notice(tr("Open a video before adding subtitles."));
        return;
    }
    auto path = file.toLocalFile();
    if (!externalSubs.contains(path))
        externalSubs.append(path);
    command({"sub-add", path, "select"});
}
void Player::stop() {
    seekTimeout.stop();
    reportedTime = 0;
    ++serial;
    loadID = 0;
    waiting = false;
    starting = false;
    active = ready = loading = ended = recovering = false;
    method.clear();
    position = length = 0;
    tracks.clear();
    chapters.clear();
    video.clear();
    externalSubs.clear();
    subToRestore.clear();
    statTimer.stop();
    command({"stop"});
    emit tracksChanged();
    emit stateChanged();
    emit mediaChanged();
    emit progress();
}
void Player::error(const QString &message) {
    stop();
    emit oops(message);
}
void Player::reportRenderer(bool ok) {
    if (!ok) {
        rendererOk = false;
        error(tr("Could not start OpenGL. Check your graphics driver."));
        return;
    }
    rendererOk = true;
    if (waiting) {
        waiting = false;
        begin(false, !resumeAfterLoad);
    }
}
void Player::start(QVariantMap o, bool again, bool stayPaused) {
    if (again && (!active || video.isEmpty()))
        return;
    if (!again) {
        if (selection.isEmpty())
            return;
        video = selection;
        discard();
        position = 0;
        length = video["duration"].toDouble();
        emit newVideo();
        externalSubs.clear();
        subToRestore.clear();
        savedTrack.clear();
        savedSub.clear();
    }
    applied = clean(o);
    failures = 0;
    recovering = false;
    slow = 0;
    begin(again, stayPaused);
}
static int load_with_options(mpv_handle *mpv, uint64_t id, const QString &path,
                             const QMap<QString, QString> &opts) {
    QByteArray op = "loadfile", name = path.toUtf8(), flag = "replace";
    QList<QByteArray> keys, values;
    for (auto it = opts.cbegin(); it != opts.cend(); ++it) {
        keys << it.key().toUtf8();
        values << it.value().toUtf8();
    }
    QList<char *> k;
    QList<mpv_node> v;
    for (int i = 0; i < keys.size(); i++) {
        k << keys[i].data();
        mpv_node val{};
        val.format = MPV_FORMAT_STRING;
        val.u.string = values[i].data();
        v << val;
    }
    mpv_node_list options{};
    options.num = k.size();
    options.keys = k.data();
    options.values = v.data();
    mpv_node a[5]{};
    for (int i = 0; i < 3; i++)
        a[i].format = MPV_FORMAT_STRING;
    a[0].u.string = op.data();
    a[1].u.string = name.data();
    a[2].u.string = flag.data();
    a[3].format = MPV_FORMAT_INT64;
    a[3].u.int64 = -1;
    a[4].format = MPV_FORMAT_NODE_MAP;
    a[4].u.list = &options;
    mpv_node_list list{};
    list.num = 5;
    list.values = a;
    mpv_node cmd{};
    cmd.format = MPV_FORMAT_NODE_ARRAY;
    cmd.u.list = &list;
    return mpv_command_node_async(mpv, id, &cmd);
}
void Player::begin(bool keep, bool stayPaused) {
    seekTimeout.stop();
    reportedTime = position;
    ++serial;
    auto id = serial;
    if (keep && ready) {
        savedTrack = audioId > 0 ? QString::number(audioId) : QString();
        savedSub = subId > 0 ? QString::number(subId) : QString("no");
        subToRestore.clear();
        for (const auto &row : tracks) {
            auto t = row.toMap();
            if (t["type"] == "sub" && t["id"].toInt() == subId && t["external"].toBool()) {
                subToRestore = t["external-filename"].toString();
                if (subToRestore.isEmpty() && !externalSubs.isEmpty())
                    subToRestore = externalSubs.last();
            }
        }
    }
    auto pos = keep && !ended ? position : 0.;
    active = true;
    ready = false;
    loading = true;
    ended = false;
    videoPresent = false;
    auto source = video["fps"].toDouble();
    int fps = applied["fps"].toInt(), scale = applied["scale"].toInt();
    auto mode = applied["engine"].toString();
    if (source >= fps - .01 || source < 1)
        fps = 0;
    if (!fps)
        method = "off";
    else if (mode == "blend" || !hasFlow())
        method = "blend";
    else if (mode == "flow" || !hasRife())
        method = "flow";
    else if (mode == "auto" && (fps > 60 || video["width"].toInt() > 2400))
        method = "flow";
    else
        method = "rife";
    // Do not downsample a 4K source to an intermediate 1440p texture.
    const int width = video["width"].toInt(), height = video["height"].toInt();
    if (software || (scale && (height >= scale || width >= scale * 16 / 9)))
        scale = 0;
    const auto rate = std::max(double(fps), source);
    const char *variant = rate > 60
                              ? (scale > 1440 || method == "rife" ? "profile-S.glsl" : "profile-M.glsl")
                          : (width > 1920 || height > 1080) ? "profile-M.glsl"
                                                            : "profile-L.glsl";
    auto shader = scale ? variant : "";
    target = fps;
    QString glsl = scale ? root + "/assets/shaders/" + shader : QString();
    QString vf;
    if (method == "blend") {
        vf = QString("lavfi=[framerate=fps=%1]").arg(fps);
    } else if (fps) {
        QString script = backend + "/motion.vpy";
        vf = QString("vapoursynth=file=%%1%%2:buffered-frames=6:concurrent-frames=3:user-data=%3-%4-%5")
                 .arg(script.toUtf8().size())
                 .arg(script)
                 .arg(fps)
                 .arg(method)
                 .arg(source, 0, 'f', 8);
    }
    if (qEnvironmentVariableIsSet("AKI_TRACE"))
        qInfo() << "load" << video.value("name") << vf << glsl << pos << source;
    applied["actualFps"] = fps;
    applied["actualScale"] = scale;
    applied["shader"] = shader;
    applied["method"] = method;
    emit mediaChanged();
    emit stateChanged();
    if (!rendererOk) {
        resumeAfterLoad = !stayPaused;
        waiting = true;
        return;
    }
    statTimer.stop();
    resetStats();
    loadTimer.restart();
    starting = true;
    QMap<QString, QString> options{
        {"vf", vf}, {"glsl-shaders", glsl}, {"start", QString::number(pos, 'f', 6)}};
    if (keep && !savedTrack.isEmpty())
        options.insert("aid", savedTrack);
    if (keep && !savedSub.isEmpty() && subToRestore.isEmpty())
        options.insert("sid", savedSub);
    // Do not start the audio clock until the first OpenGL frame and subtitle
    // renderer have initialized. Otherwise shader compilation drops the opening.
    resumeAfterLoad = !stayPaused;
    set("pause", true);
    loadID = uint64_t(id) + 100;
    if (load_with_options(handle, loadID, video["path"].toString(), options) < 0) {
        error(tr("Could not load the video."));
        return;
    }
    QTimer::singleShot(24000, this, [this, id] {
        if (id == serial && loading) {
            if (method != "off")
                recover();
            else
                error(tr("Loading timed out. Check the file."));
        }
    });
}
void Player::recover(bool shader) {
    if (!active || recovering)
        return;
    recovering = true;
    int id = serial;
    QTimer::singleShot(0, this, [this, shader, id] {
        if (serial != id)
            return;
        recovering = false;
        if (++failures > 4) {
            error(tr("Processing failed. Try opening the file with enhancements off."));
            return;
        }
        if (shader && applied["scale"].toInt()) {
            applied["scale"] = 0;
            emit notice(tr("Anime4K failed. Upscaling is off for this video."));
        } else if (method == "rife") {
            applied["engine"] = "flow";
            emit notice(tr("RIFE unavailable. Using NVIDIA Optical Flow."));
        } else if (method == "flow") {
            applied["engine"] = "blend";
            emit notice(tr("NVIDIA Optical Flow unavailable. Blending adjacent frames."));
        } else if (method == "blend") {
            applied["fps"] = 0;
            emit notice(tr("Interpolation unavailable. Playing at the source frame rate."));
        } else {
            error(tr("Unable to play this video."));
            return;
        }
        begin(true, loading ? !resumeAfterLoad : paused);
    });
}

static int trackId(QVariant x) {
    bool ok = false;
    auto id = x.toInt(&ok);
    return ok && id > 0 ? id : -1;
}
void Player::changed(mpv_event_property *p) {
    if (!p->data || p->format != MPV_FORMAT_NODE)
        return;
    QVariant val = fromNode(*static_cast<mpv_node *>(p->data));
    QByteArray key = p->name;
    if (key == "volume") {
        volume = val.toDouble();
        emit stateChanged();
    } else if (key == "pause") {
        paused = val.toBool();
        emit stateChanged();
    } else if (key == "mute") {
        muted = val.toBool();
        emit stateChanged();
    } else if (!active)
        return;
    else if (key == "time-pos") {
        bool ok = false;
        const double time = val.toDouble(&ok);
        if (!ok || !std::isfinite(time))
            return;
        reportedTime = time;
        // A command reply confirms dispatch, not which frame is on screen.
        // Allow for rounding to a nearby frame. The timeout covers unseekable media.
        if (!seekTimeout.isActive() || (seekAccepted && std::abs(time - position) < .125))
            syncPosition();
    } else if (key == "duration") {
        if (val.toDouble() > 0)
            length = val.toDouble();
        emit mediaChanged();
    } else if (key == "video-params") {
        if (val.toMap()["w"].toInt() > 0)
            videoPresent = true;
    } else if (key == "track-list") {
        tracks = val.toList();
        for (auto t : tracks)
            if (t.toMap().value("type") == "video")
                videoPresent = true;
        emit tracksChanged();
    } else if (key == "chapter-list") {
        chapters = val.toList();
        emit tracksChanged();
    } else if (key == "aid") {
        audioId = trackId(val);
        emit tracksChanged();
    } else if (key == "sid") {
        subId = trackId(val);
        emit tracksChanged();
    } else if (key == "eof-reached") {
        ended = val.toBool();
        emit stateChanged();
    } else if (key == "avsync")
        av = val.toDouble();
    else if (key == "frame-drop-count")
        drops = val.toInt();
    else if (key == "decoder-frame-drop-count")
        decoderDrops = val.toInt();
    else if (key == "estimated-vf-fps")
        stats["vfFps"] = val.toDouble();
}
void Player::events() {
    scheduled.store(false);
    for (;;) {
        auto ev = mpv_wait_event(handle, 0);
        if (ev->event_id == MPV_EVENT_NONE)
            break;
        switch (ev->event_id) {
        case MPV_EVENT_COMMAND_REPLY:
            if (seekTimeout.isActive() && ev->reply_userdata == seekID) {
                if (ev->error < 0)
                    syncPosition();
                else
                    seekAccepted = true;
            }
            if (ev->error < 0 && ev->reply_userdata == loadID && loadID)
                error(tr("Could not open this file. Check its permissions."));
            break;
        case MPV_EVENT_PROPERTY_CHANGE:
            changed(static_cast<mpv_event_property *>(ev->data));
            break;
        case MPV_EVENT_START_FILE:
            starting = false;
            break;
        case MPV_EVENT_FILE_LOADED:
            if (active && !starting) {
                // mpv can discard IDs when the previous track layout included a sidecar.
                // Re-apply per-file selections after its automatic language choice.
                if (!savedTrack.isEmpty())
                    set("aid", savedTrack);
                for (const auto &sub : externalSubs) {
                    const bool select = !subToRestore.isEmpty() &&
                        (QFileInfo(sub) == QFileInfo(QDir::fromNativeSeparators(subToRestore)) ||
                         (externalSubs.size() == 1 && QFileInfo(sub).fileName() ==
                                                         QFileInfo(subToRestore).fileName()));
                    if (qEnvironmentVariableIsSet("AKI_TRACE"))
                        qInfo() << "restore sub" << sub << subToRestore << select;
                    command({"sub-add", sub, select ? "select" : "auto"});
                }
                if (!savedSub.isEmpty() && subToRestore.isEmpty())
                    set("sid", savedSub);
                emit loaded();
            }
            break;
        case MPV_EVENT_PLAYBACK_RESTART:
            if (active && !starting) {
                bool first = !ready;
                ready = true;
                loading = false;
                ended = false;
                resetStats();
                statTimer.start();
                emit stateChanged();
                if (first) {
                    if (resumeAfterLoad) {
                        resumeAfterLoad = false;
                        QTimer::singleShot(35, this, [this, id = serial] {
                            if (active && ready && id == serial)
                                pause(false);
                        });
                    }
                    emit firstFrame();
                    if (qEnvironmentVariableIsSet("AKI_TRACE"))
                        qInfo() << "playback after" << loadTimer.elapsed() << "ms";
                }
            }
            break;
        case MPV_EVENT_END_FILE: {
            auto end = static_cast<mpv_event_end_file *>(ev->data);
            if (!active || starting || recovering || end->reason == MPV_END_FILE_REASON_STOP)
                break;
            if (end->reason == MPV_END_FILE_REASON_ERROR) {
                qWarning() << "end file" << mpv_error_string(end->error);
                if (method != "off" && end->error == MPV_ERROR_VO_INIT_FAILED)
                    recover();
                else
                    error(tr("Playback failed. Check the file and its format."));
            } else if (end->reason == MPV_END_FILE_REASON_EOF) {
                ended = true;
                loading = false;
                emit stateChanged();
            }
            break;
        }
        case MPV_EVENT_LOG_MESSAGE: {
            auto m = static_cast<mpv_event_log_message *>(ev->data);
            const QByteArray text(m->text), prefix(m->prefix);
            if (qEnvironmentVariableIsSet("AKI_TRACE") || m->log_level <= MPV_LOG_LEVEL_ERROR)
                qInfo().noquote() << prefix << text.trimmed();
            if (!active || starting || m->log_level > MPV_LOG_LEVEL_ERROR)
                break;
            if (method != "off" &&
                (prefix.contains("vapoursynth") || text.contains("VapourSynth") ||
                 text.contains("filter failed") || (method == "blend" && prefix.contains("lavfi")) ||
                 text.contains("vapoursynth") || text.contains("AkiMotion")) &&
                !text.contains("EOF or filter") && !text.contains("EOF/end") && !text.contains("drain"))
                recover();
            else if (applied["scale"].toInt() && (text.contains("shader compilation failed") ||
                                                  text.contains("shader compile log") ||
                                                  text.contains("Failed to parse user shader")))
                recover(true);
            break;
        }
        default:
            break;
        }
    }
}
void Player::resetStats() {
    if (counters)
        counters(lastStats);
    frames.exchange(0);
    sampleTimer.restart();
    oldPos = position;
    lastDrops = drops + decoderDrops;
    stats = {{"rate", 0.}, {"generated", 0}, {"cut", 0},   {"drops", 0},
             {"sync", 0},  {"out", 0},       {"vfFps", 0.}};
    emit metrics();
}
void Player::collect() {
    const double t = sampleTimer.restart() / 1000.;
    const int rendered = frames.exchange(0), dropped = drops + decoderDrops;
    int64_t cur[6]{};
    if (counters)
        counters(cur);
    if (active && ready && !paused && !ended && t > .2) {
        double actual = rendered / t;
        stats["rate"] = actual;
        stats["out"] = qlonglong(cur[0] - lastStats[0]);
        stats["generated"] = qlonglong(cur[1] - lastStats[1]);
        stats["cut"] = qlonglong(cur[2] - lastStats[2]);
        stats["drops"] = dropped;
        stats["sync"] = int(std::round(av * 1000));
        stats["time"] = position;
        if (qEnvironmentVariableIsSet("AKI_TRACE"))
            qInfo() << "stats" << position << actual << stats["generated"].toInt()
                    << stats["out"].toInt() << stats["vfFps"].toDouble() << "drop" << dropped << "sync"
                    << av;
        double expected = target > 0 ? target : video["fps"].toDouble();
        if (expected > 0 && oldPos > 0 && std::abs(position - oldPos - t) < .3 &&
            (dropped - lastDrops > expected * .1 || std::abs(av) > .22))
            slow++;
        else
            slow = 0;
        if (slow >= 3) {
            if (applied["engine"] == "auto" && method == "rife") {
                applied["engine"] = "flow";
                emit notice(tr("Switched to NVIDIA Optical Flow for smoother playback."));
                slow = 0;
                begin(true, false);
                return;
            }
            if (slow == 3)
                emit notice(tr("Dropping frames. Try a lower frame rate or resolution."));
        }
        emit metrics();
    }
    std::copy_n(cur, 6, lastStats);
    oldPos = position;
    lastDrops = dropped;
}
