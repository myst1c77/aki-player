#pragma once
#include "exportplan.h"
#include <QProcess>
#include <QSettings>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>

class Exporter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString phase MEMBER phase NOTIFY changed)
    Q_PROPERTY(QString engine MEMBER engine NOTIFY changed)
    Q_PROPERTY(QString note MEMBER note NOTIFY changed)
    Q_PROPERTY(QString failure MEMBER failure NOTIFY changed)
    Q_PROPERTY(QString details MEMBER details NOTIFY changed)
    Q_PROPERTY(double progress MEMBER progress NOTIFY changed)
    Q_PROPERTY(double speed MEMBER speed NOTIFY changed)
    Q_PROPERTY(double remaining MEMBER remaining NOTIFY changed)
    Q_PROPERTY(QString path MEMBER path NOTIFY changed)
    Q_PROPERTY(QUrl file READ file NOTIFY changed)
    Q_PROPERTY(QString fileSize READ fileSize NOTIFY changed)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
  public:
    explicit Exporter(const QString &data, QObject *parent = nullptr);
    ~Exporter() override;
    bool busy() const { return phase == "prepare" || phase == "render" || phase == "verify"; }
    QString phase = "idle", engine, note, failure, details, path;
    double progress = 0., speed = 0., remaining = -1.;
    QUrl file() const { return QUrl::fromLocalFile(path); }
    QString fileSize() const;
    QVariantList recent() const;
    Q_INVOKABLE QVariantMap describe(const QVariantMap &source, const QVariantMap &options) const;
    Q_INVOKABLE QUrl suggested(const QVariantMap &source, const QVariantMap &options) const;
    Q_INVOKABLE QString displayPath(const QUrl &url) const;
    Q_INVOKABLE bool start(const QVariantMap &source, const QVariantMap &options, const QUrl &target);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool reveal(const QUrl &url) const;
    Q_INVOKABLE void refresh() { emit recentChanged(); }
    Q_INVOKABLE void forgetHistory();
  signals:
    void changed();
    void recentChanged();
    void finished();
  private:
    QString root;
    QSettings prefs;
    ExportPlan plan;
    std::unique_ptr<QTemporaryDir> temp;
    QString intermediate;
    QStringList candidates;
    QString codec;
    bool shader = false, cancelling = false;
    QProcess process;
    QByteArray report, errors;
    int attempt = 0;
    void chooseEncoder();
    void render();
    void verify();
    void publish();
    void fail(const QString &message);
    void launch(const QString &program, const QStringList &arguments, int timeout = 0);
    void processDone(int code, QProcess::ExitStatus exit);
    void readProgress();
    void readErrors();
    void finish(const QString &state);
};
