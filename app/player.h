#pragma once
#include <QtCore>
#include <array>
#include <atomic>
#include <mpv/client.h>

class Player : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap defaults READ defaults NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantMap video MEMBER video NOTIFY mediaChanged)
    Q_PROPERTY(QVariantMap selection MEMBER selection NOTIFY mediaChanged)
    Q_PROPERTY(QVariantMap applied MEMBER applied NOTIFY mediaChanged)
    Q_PROPERTY(QVariantMap stats MEMBER stats NOTIFY metrics)
    Q_PROPERTY(QVariantList tracks MEMBER tracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList chapters MEMBER chapters NOTIFY tracksChanged)
    Q_PROPERTY(int audioId MEMBER audioId NOTIFY tracksChanged)
    Q_PROPERTY(int subId MEMBER subId NOTIFY tracksChanged)
    Q_PROPERTY(double position MEMBER position NOTIFY progress)
    Q_PROPERTY(double length MEMBER length NOTIFY mediaChanged)
    Q_PROPERTY(bool active MEMBER active NOTIFY stateChanged)
    Q_PROPERTY(bool ready MEMBER ready NOTIFY stateChanged)
    Q_PROPERTY(bool loading MEMBER loading NOTIFY stateChanged)
    Q_PROPERTY(bool probing MEMBER probing NOTIFY stateChanged)
    Q_PROPERTY(bool paused MEMBER paused NOTIFY stateChanged)
    Q_PROPERTY(bool muted MEMBER muted NOTIFY stateChanged)
    Q_PROPERTY(bool ended MEMBER ended NOTIFY stateChanged)
    Q_PROPERTY(double volume MEMBER volume NOTIFY stateChanged)
    Q_PROPERTY(QString method MEMBER method NOTIFY stateChanged)
    Q_PROPERTY(bool software MEMBER software CONSTANT)
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    Q_PROPERTY(bool hasFlow READ hasFlow CONSTANT)
    Q_PROPERTY(bool hasRife READ hasRife CONSTANT)
    Q_PROPERTY(QUrl downloads READ downloads CONSTANT)
  public:
    explicit Player(const QString &root, bool software = false, QObject *parent = nullptr);
    const bool software;
    ~Player() override;
    mpv_handle *handle = nullptr;
    QString root;
    QVariantMap video, selection, applied, stats;
    QVariantList tracks, chapters;
    double position = 0, length = 0, volume = 70;
    int audioId = -1, subId = -1;
    bool paused = false, muted = false, ended = false, active = false, ready = false, loading = false,
         probing = false;
    QString method;
    std::atomic<int> frames{0};
    static QVariantMap clean(const QVariantMap &options);
    QVariantMap defaults() const;
    QUrl downloads() const;
    QString language() const;
    Q_INVOKABLE void toggleLanguage();
    Q_INVOKABLE void persist(QVariantMap options);
    Q_INVOKABLE void open(QUrl url);
    Q_INVOKABLE void discard();
    Q_INVOKABLE void start(QVariantMap options, bool again = false, bool stayPaused = false);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void pause(bool p);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void seek(double at);
    Q_INVOKABLE void frameStep(int direction);
    Q_INVOKABLE void changeVolume(double level);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void track(QString kind, int id);
    Q_INVOKABLE void subtitle(QUrl url);
    Q_INVOKABLE void chapter(int offset);
    Q_INVOKABLE void reportRenderer(bool ok);
    Q_INVOKABLE void clearDefaults();
    Q_INVOKABLE bool localFile(QUrl url);
    Q_INVOKABLE QUrl userFolder() const;
    bool hasFlow() const { return counters != nullptr; }
    bool hasRife() const { return hasFlow() && QFileInfo::exists(backend + "/rife.engine"); }
    void flush();
    bool eventFilter(QObject *, QEvent *) override;
    Q_INVOKABLE bool manualDrop() const { return forcePrompt; }
    bool forcePrompt = false;
  signals:
    void preferencesChanged();
    void languageChanged();
    void stateChanged();
    void mediaChanged();
    void progress();
    void metrics();
    void paintNeeded();
    void tracksChanged();
    void selected();
    void newVideo();
    void notice(const QString &text);
    void oops(const QString &text);
    void firstFrame();
    void loaded();

  private:
    QSettings prefs;
    const QString backend;
    QLibrary motion;
    using CounterFn = void (*)(int64_t *);
    CounterFn counters = nullptr;
    QElapsedTimer sampleTimer, loadTimer;
    int64_t lastStats[6]{};
    double oldPos = 0, av = 0, target = 0;
    int drops = 0, decoderDrops = 0, serial = 0, job = 0, failures = 0;
    int lastDrops = 0, slow = 0;
    bool recovering = false, rendererOk = false, waiting = false, starting = false, videoPresent = false;
    bool resumeAfterLoad = false;
    QString savedTrack, savedSub;
    QStringList externalSubs;
    QString subToRestore;
    QString lastDirectory;
    QPointer<QProcess> probe, poster;
    std::atomic<bool> scheduled{false};
    uint64_t loadID = 0;
    QTimer statTimer;
    void resetStats();
    void collect();
    void begin(bool keep, bool pausedAfter);
    void set(const char *name, const QVariant &value);
    bool command(const QStringList &args, uint64_t request = 0);
    uint64_t seekID = uint64_t{1} << 32;
    bool seekAccepted = false;
    double reportedTime = 0;
    QTimer seekTimeout;
    void syncPosition();
    void changed(mpv_event_property *p);
    void events();
    void error(const QString &s);
    void recover(bool shader = false);
    void snapshot(const QString &path, double duration, int ticket);
    void probed(const QString &path, const QByteArray &data, int ticket);
};
