#include "../app/player.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGuiApplication>
#include <QMimeData>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <stdexcept>
namespace {
QQuickItem *locate(QQuickItem *item, const QString &name) {
    if (item->objectName() == name)
        return item;
    for (auto child : item->childItems())
        if (auto a = locate(child, name))
            return a;
    return nullptr;
}
class QA {
  public:
    QQuickWindow *w;
    Player *p;
    QString mode = qEnvironmentVariable("AKI_CASE");
    QString dir = qEnvironmentVariable("AKI_SHOTS");
    QString video = qEnvironmentVariable("AKI_INPUT");
    QString f = qEnvironmentVariable("AKI_FPS", "60");
    QString h = qEnvironmentVariable("AKI_HEIGHT", "1440");
    QString e = qEnvironmentVariable("AKI_ENGINE_TEST", "auto");
    int wait = qEnvironmentVariable("AKI_WAIT", "3800").toInt();
    QQuickItem *item(const QString &name) {
        auto r = locate(w->contentItem(), name);
        if (!r)
            throw std::runtime_error(("Not found " + name).toStdString());
        return r;
    }
    void check(bool ok, const QString &msg) {
        if (!ok)
            throw std::runtime_error(msg.toStdString());
        qInfo().noquote() << "OK" << msg;
    }
    void shot(QString name) {
        if (dir.isEmpty() || mode == "bench")
            return;
        QTest::qWait(130);
        auto image = w->grabWindow();
        bool saved = image.save(dir + "/" + name + ".png");
        qInfo() << "shot" << name << image.size() << saved;
    }
    void click(QString name, double frac = .5) {
        auto r = item(name);
        if (!r->isVisible() || !r->isEnabled())
            throw std::runtime_error(("Not clickable " + name).toStdString());
        auto pt = r->mapToScene({r->width() * frac, r->height() / 2}).toPoint();
        qInfo() << "click" << name << pt;
        QTest::mouseMove(w, pt);
        QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, pt, 30);
        QTest::qWait(145);
    }
    void key(Qt::Key k) {
        QTest::keyClick(w, k);
        QTest::qWait(160);
    }
    template <class P> bool until(P test, int ms = 13000) {
        QElapsedTimer clock;
        clock.start();
        while (!test() && clock.elapsed() < ms)
            QTest::qWait(30);
        return test();
    }
    void drop(const QString &path, bool manual = false) {
        QMimeData m;
        m.setUrls({QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath())});
        QPoint pt{w->width() / 2, w->height() / 2};
        auto mod = manual ? Qt::ShiftModifier : Qt::NoModifier;
        const auto actions = Qt::CopyAction | Qt::MoveAction | Qt::LinkAction;
        QDragEnterEvent enter(pt, actions, &m, Qt::LeftButton, mod);
        QGuiApplication::sendEvent(w, &enter);
        QDragMoveEvent mv(pt, actions, &m, Qt::LeftButton, mod);
        QGuiApplication::sendEvent(w, &mv);
        if (mode == "home")
            shot("drop");
        QDropEvent d(pt, actions, &m, Qt::LeftButton, mod);
        QGuiApplication::sendEvent(w, &d);
        check(d.isAccepted() && d.dropAction() == Qt::CopyAction,
              "accepted drag and drop without moving the file");
    }
    void execute() {
        w->resize(1140, 728);
        QTest::qWait(480);
        if (mode == "invalid") {
            int errors = 0;
            auto connection =
                QObject::connect(p, &Player::oops, w, [&errors](const QString &) { ++errors; });
            drop(video);
            const bool failed = until([&] { return errors > 0; }, 3000);
            QObject::disconnect(connection);
            check(failed && !p->active && !p->probing, "unreadable video leaves the home screen usable");
            return;
        }
        if (mode == "multi") {
            click("homeSettings");
            click("closeProfile");
        }
        if (mode == "open") {
            click("choose");
            auto picker = w->findChild<QObject *>("videoPicker");
            check(picker != nullptr, "locate video picker");
            auto visible = [&] { return picker->property("visible").toBool(); };
            check(until(visible, 3000) && w->property("dialog").toBool(), "open file chooser");
            QTest::qWait(350);
            // An embedded Qt Quick dialog has no separate window to receive test keys.
            if (auto modal = QGuiApplication::modalWindow())
                QTest::keyClick(modal, Qt::Key_Escape);
            else
                check(QMetaObject::invokeMethod(picker, "reject"), "reject embedded file chooser");
            check(until([&] { return !visible() && !w->property("dialog").toBool(); }, 3000),
                  "cancel file chooser");
            return;
        }
        if (mode == "home") {
            shot("home");
            if (!dir.isEmpty()) {
                w->resize(1280, 640);
                shot("social");
                w->resize(1140, 728);
                QTest::qWait(150);
            }
            click("homeSettings");
            shot("prefs");
            click("closeProfile");
            w->resize(780, 525);
            shot("small");
            w->resize(1140, 728);
        }
        bool haveInput = !video.isEmpty();
        if (haveInput)
            drop(video, mode == "manual");
        if (mode == "resume") {
            check(until([&] { return p->ready; }), "autoloaded");
            check(!item("profile")->property("display").toBool(), "no prompt");
            check(p->applied["fps"].toInt() == f.toInt() && p->applied["scale"].toInt() == h.toInt(),
                  "defaults restored");
            QTest::qWait(1200);
            return;
        }
        check(until([&] { return item("profile")->property("display").toBool(); }, 3000), "prompt");
        if (haveInput)
            until([&] { return !p->selection["thumb"].toString().isEmpty(); }, 2800);
        QTest::qWait(155);
        shot("profile");
        if (mode == "home") {
            w->resize(780, 525);
            shot("profile-small");
            w->resize(1140, 728);
            QTest::qWait(160);
            click("fps-120");
            click("scale-2160");
            click(p->hasFlow() ? "engine-flow" : "engine-blend");
            click("remember");
            shot("profile-remember");
            click("skip");
            click("confirm");
            check(p->defaults()["skip"].toBool(), "skip saved");
            check(p->defaults()["fps"].toInt() == 120, "fps saved");
            check(until([&] { return p->ready; }), "home test started");
            QTest::qWait(1700);
            shot("home-test");
            return;
        }
        if (mode == "manual") {
            click("closeProfile");
            click("homeSettings");
            click("secondary");
            check(!p->defaults()["saved"].toBool(), "reset saved settings");
            return;
        }
        click("fps-" + f);
        click("scale-" + h);
        if (f != "0")
            click("engine-" + e);
        click("confirm");
        check(until([&] { return p->ready; }, 17000), "video started");
        qInfo() << "effective" << p->method << p->applied;
        QTest::qWait(780);
        shot("playing");
        if (mode == "idle") {
            auto watch = item("watch");
            const auto controls = [&] { return watch->property("controls").toBool(); };
            auto hidden = [&] {
                return !controls() && !item("homeBack")->isEnabled() && !item("playPause")->isEnabled();
            };
            QTest::mouseMove(w, QPoint(570, 350));
            check(until(hidden, 3300), "controls hide while playing");
            QTest::qWait(255);
            shot("clean");
            key(Qt::Key_Space);
            check(p->paused && controls(), "pause briefly reveals controls");
            key(Qt::Key_F);
            QTest::mouseMove(w, QPoint(w->width() / 2, w->height() / 2));
            check(until(hidden, 3500), "fullscreen controls hide while paused");
            QTest::qWait(320);
            check(hidden(), "still hidden after the transition");
            shot("paused-clean");
            QTest::mouseMove(w, QPoint(w->width() / 2 + 45, w->height() / 2 - 40));
            check(until(controls, 650), "movement restores both bars");
            QTest::qWait(250);
            shot("restored");
            key(Qt::Key_Escape);
            QTest::qWait(160);
            auto btn = item("playPause");
            QTest::mouseMove(w, btn->mapToScene({15, 15}).toPoint());
            QTest::qWait(3100);
            check(hidden(), "hover alone does not pin the controls");
            QTest::mouseMove(w, QPoint(230, 280));
            check(until(controls, 650), "movement after hover restores controls");
            key(Qt::Key_A);
            QTest::qWait(3000);
            check(controls(), "menus stay open until dismissed");
            key(Qt::Key_Escape);
            return;
        }

        if (mode == "multi") {
            key(Qt::Key_Space);
            check(p->paused, "pause on space");
            check(p->audioId == 2 && p->subId == 1, "languages");
            click("audio");
            click("audio-1");
            check(p->audioId == 1, "new audio track");
            click("subs");
            click("sub--1");
            check(p->subId == -1, "disable subtitles");
            drop(qEnvironmentVariable("AKI_SUBTITLE"));
            QTest::qWait(240);
            check(p->subId > 1, "external sub dropped");
            key(Qt::Key_F1);
            check(until([&] { return p->ready && p->method == "off"; }), "original");
            check(until([&] { return p->audioId == 1 && p->subId == 2; }, 1400), "tracks preserved");
            key(Qt::Key_F3);
            check(until([&] {
                      return p->ready && p->method != "off" && p->applied["scale"].toInt() == 0;
                  }),
                  "fps only");
            key(Qt::Key_F4);
            check(until([&] {
                      return p->ready && p->method != "off" && p->applied["scale"].toInt() == 1440;
                  }),
                  "both");
            key(Qt::Key_F5);
            check(until([&] { return p->ready && p->applied["fps"].toInt() == 120; }), "next fps");
            key(Qt::Key_F2);
            check(until([&] {
                      return p->ready && p->applied["fps"].toInt() == 0 &&
                             p->applied["scale"].toInt() == 1440;
                  }),
                  "scale only");
            p->seek(5.5);
            p->pause(false);
            check(until([&] { return p->ended; }, 12000), "reached end");
            p->toggle();
            check(until([&] { return !p->ended && p->position < 2 && !p->paused; }, 3000), "replay");
            drop(video);
            QTest::qWait(400);
            key(Qt::Key_Escape);
            QTest::qWait(400);
            check(!p->paused && p->active, "cancel new movie");
            return;
        }
        if (mode == "controls") {
            key(Qt::Key_Space);
            check(p->paused, "pause");
            shot("paused");
            click("subs");
            shot("subtitles");
            key(Qt::Key_Escape);
            click("audio");
            shot("audio");
            key(Qt::Key_Escape);
            click("mute");
            check(p->muted, "mute");
            click("mute");
            key(Qt::Key_I);
            shot("stat");
            click("seek", .6);
            QTest::qWait(980);
            check(std::abs(p->position - .6 * p->length) < .65, "seek");
            click("liveSettings");
            shot("during");
            click("fps-48");
            click("scale-0");
            click("confirm");
            check(until([&] { return p->ready && p->applied["fps"].toInt() == 48; }), "changed profile");
            check(p->paused, "pause after changing");
            key(Qt::Key_Space);
            QTest::qWait(1100);
            qInfo() << "after seek" << p->position;
            key(Qt::Key_F);
            shot("fullscreen");
            key(Qt::Key_Escape);
            key(Qt::Key_Escape);
            shot("returned");
            check(!p->active, "back to home");
            return;
        }
        QTest::qWait(wait);
        shot("running");
        check(p->active, "remains active");
        check(p->position > 1.7, "position advances");
        qInfo() << "total" << p->position << p->stats;
    }
};
} // namespace
void runTests(QQuickWindow *w, Player *p) {
    if (!qEnvironmentVariableIsSet("AKI_CASE"))
        return;
    QObject::connect(p, &Player::oops, p, [](const QString &msg) { qInfo() << "ERROR" << msg; });
    QObject::connect(p, &Player::notice, p, [](const QString &msg) { qInfo() << "notice" << msg; });
    QTimer::singleShot(0, w, [w, p] {
        QA test{w, p};
        try {
            test.execute();
            qInfo() << "PASS";
            QCoreApplication::exit(0);
        } catch (const std::exception &e) {
            qWarning() << "FAIL" << e.what();
            test.shot("fail");
            QCoreApplication::exit(1);
        }
    });
}
