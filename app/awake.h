#pragma once
#include "player.h"
#include <QWindow>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusPendingReply>
#include <optional>

// Temporary KDE request tied to the playback window. Never change the user's
// power profile or generate fake keyboard/mouse events.
class PlaybackAwake final : public QObject {
    QDBusConnection bus = QDBusConnection::sessionBus();
    QWindow *window;
    Player *player;
    bool pending = false;
    std::optional<uint> cookie;
    static QDBusMessage request(const QString &name) {
        return QDBusMessage::createMethodCall("org.freedesktop.ScreenSaver",
                                              "/org/freedesktop/ScreenSaver",
                                              "org.freedesktop.ScreenSaver", name);
    }
    bool watching() const {
        return window->isVisible() && window->visibility() != QWindow::Minimized && player->active &&
               player->ready && !player->paused && !player->ended;
    }
    void release() {
        if (cookie) {
            bus.send(request("UnInhibit") << *cookie);
            cookie.reset();
        }
    }
    void update() {
        if (!watching()) {
            release();
            return;
        }
        if (pending || cookie || !bus.isConnected())
            return;
        pending = true;
        auto msg = request("Inhibit");
        msg << QString("Aki Player") << QString(QObject::tr("Playing a video"));
        auto call = new QDBusPendingCallWatcher(bus.asyncCall(msg), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            QDBusPendingReply<uint> reply = *w;
            pending = false;
            w->deleteLater();
            if (!reply.isError()) {
                cookie = reply.value();
                if (!watching())
                    release();
            }
        });
    }

  public:
    PlaybackAwake(QWindow *w, Player *p) : QObject(w), window(w), player(p) {
        connect(p, &Player::stateChanged, this, &PlaybackAwake::update);
        connect(w, &QWindow::visibilityChanged, this, &PlaybackAwake::update);
        connect(qApp, &QCoreApplication::aboutToQuit, this, &PlaybackAwake::release);
    }
    ~PlaybackAwake() override { release(); }
};
