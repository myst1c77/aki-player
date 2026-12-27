#pragma once
#include <QCoreApplication>
#include <QStringList>
#include <QVariantMap>

// An immutable snapshot of the source and user choices, independent of playback.
struct ExportPlan {
    Q_DECLARE_TR_FUNCTIONS(ExportPlan)
  public:
    QString input, format, look, error;
    int width = 0, height = 0;
    int videoIndex = -1, audioIndex = -1;
    int interpolate = 0;
    double fps = 0, start = 0, duration = 0, videoDuration = 0;
    bool clip = false, cpu = false, hdr = false;
    QString transfer, matrix, primaries;

    ExportPlan() = default;
    ExportPlan(const QVariantMap &source, const QVariantMap &options);
    QStringList encoders() const;
    QStringList probeArguments(const QString &encoder) const;
    QStringList arguments(const QString &encoder, bool useShader, const QString &path) const;
    QString videoFilter(bool useShader) const;
    QString suffix() const;
    QVariantMap describe() const;
};
