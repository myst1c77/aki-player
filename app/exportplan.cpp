#include "exportplan.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QThread>
#include <algorithm>
#include <cmath>

namespace {
int even(double v) {
    return std::max(2, 2 * qRound(v * .5));
}

QString seconds(double value) {
    return QString::number(value, 'f', 6);
}

QStringList codecOptions(const QString &encoder) {
    if (encoder == "h264_nvenc")
        return {"-c:v", encoder, "-preset", "p5", "-tune", "hq", "-rc", "vbr", "-cq", "17", "-b:v", "0"};
    if (encoder == "h264_qsv")
        return {"-c:v", encoder, "-preset", "medium", "-global_quality", "18"};
    if (encoder == "h264_amf")
        return {"-c:v", encoder, "-quality", "quality", "-rc", "cqp", "-qp_i", "17", "-qp_p", "19"};
    const auto threads = QString::number(std::clamp(QThread::idealThreadCount() - 2, 2, 16));
    if (encoder == "prores_ks")
        return {"-c:v", encoder, "-profile:v", "2", "-threads:v", threads};
    return {"-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-threads:v", threads};
}
} // namespace

ExportPlan::ExportPlan(const QVariantMap &m, const QVariantMap &o) {
    input = m["path"].toString();
    const int w = m["width"].toInt(), h = m["height"].toInt();
    double ar = m["ratio"].toDouble();
    if (input.isEmpty() || w < 1 || h < 1 || w > 32768 || h > 32768) {
        error = tr("Choose a video to export.");
        return;
    }
    if (!std::isfinite(ar) || ar < .1 || ar > 10)
        ar = double(w) / h;
    format = o.value("format", "mp4").toString();
    look = o.value("look", "film").toString();
    const int size = o.value("scale", 0).toInt();
    const int requested = o.value("fps", 0).toInt();
    if (!(format == "mp4" || format == "mov" || format == "mkv") ||
        !(look == "film" || look == "anime" || look == "none") ||
        !(requested == 0 || requested == 48 || requested == 60 || requested == 120) ||
        !(size == 0 || size == 1080 || size == 1440 || size == 2160)) {
        error = tr("Check your export settings.");
        return;
    }
    videoIndex = m.value("videoIndex", 0).toInt();
    const QVariantList tracks = m["audio"].toList();
    audioIndex = o.value("audio", tracks.isEmpty() ? -1 : tracks.first().toMap()["index"].toInt()).toInt();
    if (format != "mkv" && audioIndex != -1 &&
        std::none_of(tracks.cbegin(), tracks.cend(), [&](const QVariant &t) {
            return t.toMap()["index"].toInt() == audioIndex;
        })) {
        error = tr("Select an available audio track.");
        return;
    }
    cpu = o.value("cpu", false).toBool();
    hdr = m["hdr"].toBool();
    transfer = m["transfer"].toString() == "arib-std-b67" ? "arib-std-b67" : "smpte2084";
    matrix = m["colorSpace"].toString() == "bt709" ? "bt709" : "bt2020nc";
    primaries = m["primaries"].toString() == "bt709" ? "bt709" : "bt2020";
    // Use display dimensions after autorotation. The long edge is vertical on a phone.
    double boundH = h, boundW = h * ar;
    if (size > 0) {
        boundW = ar >= 1 ? size * 16. / 9 : size;
        boundH = ar >= 1 ? size : size * 16. / 9;
    }
    height = even(std::min(boundH, boundW / ar));
    width = even(std::min(boundW, boundH * ar));
    if (height > 16384 || width > 16384) {
        error = tr("Select a smaller output resolution.");
        return;
    }
    fps = m["fps"].toDouble();
    if (!std::isfinite(fps) || fps < 0 || fps > 500)
        fps = 0;
    if (fps >= 1 && requested > fps + .01) {
        interpolate = requested;
        fps = requested;
    }
    const double length = m["duration"].toDouble();
    duration = std::isfinite(length) && length > 0 ? length : 0.;
    videoDuration = m["videoDuration"].toDouble();
    clip = o.value("clip", false).toBool();
    if (clip) {
        start = o["fromSec"].toDouble();
        const double end = o["toSec"].toDouble();
        if (!std::isfinite(start) || !std::isfinite(end) || start < 0 || end <= start ||
            duration <= 0 || end > duration + .005) {
            error = tr("Set the end after the start, within the video.");
            return;
        }
        duration = std::min(duration, end) - start;
        if (duration < .001) {
            error = tr("Select at least one frame.");
            return;
        }
        if (format == "mkv") {
            error = tr("Use MP4 or MOV for a clip.");
            return;
        }
    }
}

QString ExportPlan::suffix() const {
    return "." + format;
}

QStringList ExportPlan::encoders() const {
    if (format == "mov")
        return {"prores_ks"};
    if (cpu || width > 4096 || height > 4096 || width < 128 || height < 128)
        return {"libx264"};
    return {"h264_nvenc", "h264_qsv", "h264_amf", "libx264"};
}

QStringList ExportPlan::probeArguments(const QString &encoder) const {
    // Listing a compiled-in encoder does not mean that this machine has its driver.
    const QString size = QString("%1x%2").arg(width).arg(height);
    return QStringList{"-nostdin", "-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i",
                       "color=c=black:s=" + size + ":r=30:d=0.1", "-frames:v", "2", "-an"} +
           codecOptions(encoder) + QStringList{"-f", "null", "-"};
}

QString ExportPlan::videoFilter(bool useShader) const {
    QStringList filters;
    if (hdr) {
        filters << QString("zscale=pin=%1:tin=%2:min=%3:p=%1:t=linear:npl=100").arg(primaries, transfer, matrix)
                << "format=gbrpf32le" << "zscale=p=bt709" << "tonemap=tonemap=mobius:param=0.30:desat=2"
                << "zscale=t=bt709:m=bt709:r=tv" << "format=yuv420p10le";
    }
    if (look == "film")
        filters << "hqdn3d=1.1:0.9:2.0:1.6";
    // Interpolate at source resolution before scaling. framerate checks scene cuts.
    if (interpolate)
        filters << QString("framerate=fps=%1").arg(interpolate);
    if (look == "anime" && useShader) {
        const auto shader = fps > 60 ? "profile-S.glsl" : "profile-M.glsl";
        filters << "format=yuv420p" << "hwupload"
                << QString("libplacebo=w=%1:h=%2:format=yuv420p:custom_shader_path=%3:upscaler=ewa_lanczos")
                       .arg(width).arg(height).arg(shader)
                << "hwdownload" << "format=yuv420p";
    } else {
        filters << QString("scale=%1:%2:flags=lanczos+accurate_rnd").arg(width).arg(height);
        if (look != "none")
            filters << (look == "anime" ? "unsharp=5:5:0.65:3:3:0" : "unsharp=5:5:0.38:3:3:0");
    }
    filters << "setsar=1" << (format == "mov" ? "format=yuv422p10le" : "format=yuv420p");
    return filters.join(',');
}

QStringList ExportPlan::arguments(const QString &encoder, bool useShader, const QString &path) const {
    QStringList a{"-hide_banner", "-nostdin", "-n", "-loglevel", "error", "-nostats",
                  "-stats_period", "0.35", "-progress", "pipe:1", "-filter_threads",
                  QString::number(std::clamp(QThread::idealThreadCount() / 2, 2, 8))};
    if (useShader)
        a << "-init_hw_device" << "vulkan=aki:0" << "-filter_hw_device" << "aki";
    if (start > 0)
        a << "-ss" << seconds(start);
    a << "-protocol_whitelist" << "file" << "-i" << input;
    if (clip)
        a << "-t" << seconds(duration);
    a << "-map" << QString("0:%1").arg(videoIndex);
    if (format == "mkv") {
        // Full movies can keep all original soundtracks, embedded subtitles and fonts.
        a << "-map" << "0:a?" << "-map" << "0:s?" << "-map" << "0:t?"
          << "-c:a" << "copy" << "-c:s" << "copy" << "-c:t" << "copy";
    } else {
        a << "-map_metadata" << "-1" << "-map_chapters" << "-1";
        if (audioIndex >= 0) {
            a << "-map" << QString("0:%1").arg(audioIndex) << "-ar" << "48000" << "-ac" << "2";
            if (format == "mov")
                a << "-c:a" << "pcm_s16le";
            else
                a << "-c:a" << "aac" << "-b:a" << "256k";
        } else {
            a << "-an";
        }
    }
    a << "-vf" << videoFilter(useShader);
    a += codecOptions(encoder);
    if (format != "mov")
        a << "-g" << QString::number(std::clamp(qRound(fps > 0 ? fps : 30.), 1, 240));
    if (format == "mp4")
        a << "-movflags" << "+faststart";
    if (hdr)
        a << "-color_primaries" << "bt709" << "-colorspace" << "bt709" << "-color_trc" << "bt709";
    if (interpolate)
        a << "-fps_mode" << "cfr" << "-r" << QString::number(interpolate);
    else
        a << "-fps_mode" << "vfr";
    a << "-max_muxing_queue_size" << "4096" << path;
    return a;
}

QVariantMap ExportPlan::describe() const {
    return {{"error", error}, {"width", width}, {"height", height}, {"fps", fps},
            {"duration", duration}, {"clip", clip}, {"hdr", hdr}, {"interpolate", interpolate},
            {"format", format}, {"look", look}, {"audio", audioIndex}};
}
