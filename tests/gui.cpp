#include "../app/player.h"
#include "../app/exporter.h"
#include <QQmlContext>
#include <QQmlEngine>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGuiApplication>
#include <QMimeData>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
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
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
        QPointF pt{w->width() / 2., w->height() / 2.};
#else
        QPoint pt{w->width() / 2, w->height() / 2};
#endif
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
            auto title = item("savedVideos")->property("text").toString();
            click("language");
            check(title != item("savedVideos")->property("text").toString(), "switch interface language");
            click("language");
            check(title == item("savedVideos")->property("text").toString(), "restore interface language");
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
            check(p->applied["fps"].toInt() == f.toInt() && p->applied["scale"].toInt() == (p->software ? 0 : h.toInt()),
                  "defaults restored");
            QTest::qWait(1200);
            return;
        }
        check(until([&] { return item("profile")->property("display").toBool(); }, 3000), "prompt");
        if (haveInput)
            until([&] { return !p->selection["thumb"].toString().isEmpty(); }, 2800);
        QTest::qWait(155);
        shot("profile");
        if (mode == "clip" || mode == "exportcancel") {
            auto exporter = qobject_cast<Exporter *>(QQmlEngine::contextForObject(w)
                                ->contextProperty("exporter").value<QObject *>());
            check(exporter != nullptr, "export service");
            auto sheet = item("saveSheet");
            if (mode == "exportcancel") {
                click("exportFromProfile");
                check(sheet->isVisible(), "export from picker");
                click("exportScale-2160");
                click("exportDevice-true");
                click("exportStart");
                check(exporter->busy(), "encoding started");
                const auto dest = exporter->path;
                click("cancelJob");
                check(until([&] { return exporter->phase == "cancelled"; }), "cancel completed");
                check(!QFileInfo::exists(dest) && QFileInfo::exists(video), "no partial video");
                return;
            }
            click("makeClip");
            check(until([&] { return p->ready && p->paused; }), "clip view opens paused");
            auto bar = item("clipBar");
            check(bar->isVisible(), "clip controls visible");
            auto go = [&](double t) {
                p->seek(t);
                QTest::qWait(450);
                check(std::abs(p->position - t) < .06, "exact seek");
            };
            go(1.25);
            key(Qt::Key_Period);
            check(until([&] { return p->paused && p->position > 1.27; }), "step forward");
            key(Qt::Key_Comma);
            check(until([&] { return p->paused && p->position < 1.27; }), "step back");
            key(Qt::Key_BracketLeft);
            go(3.25);
            key(Qt::Key_BracketRight);
            check(std::abs(bar->property("until").toDouble() - bar->property("start").toDouble() - 2) < .01,
                  "two second selection");
            shot("clip");
            const auto view = w->grabWindow();
            check(!view.isNull() && view.pixelColor(view.width()/3, view.height()/2).alpha() == 255,
                  "video surface is opaque");
            click("previewSelection");
            check(until([&] { return !p->paused && p->position < 2.5; }, 2500), "preview jumps to start");
            check(until([&] { return p->paused && std::abs(p->position - 3.25) < .3; }, 5000),
                  "preview stops at end");
            w->resize(780, 525);
            QTest::qWait(200);
            shot("small-clip");
            click("saveClip");
            check(sheet->isVisible() && sheet->property("useClip").toBool(), "export selected range");
            shot("small-export");
            auto changePath = item("chooseDestination");
            check(changePath->mapToScene(changePath->boundingRect().bottomLeft()).y() < w->height() - 50,
                  "save location fits a small window");
            w->resize(1140, 728);
            QTest::qWait(220);
            click("exportFps-60");
            click("exportDevice-true");
            shot("export");
            click("exportStart");
            check(until([&] { return !exporter->busy(); }, 30000), "export settled");
            check(exporter->phase == "done" && QFileInfo(exporter->path).size() > 0,
                  "output saved " + exporter->failure + " " + exporter->details);
            // The progress view and result view have different footer positions.
            // Wait for the new layout before locating the Play button.
            QSignalSpy presented(w, &QQuickWindow::frameSwapped);
            w->update();
            check(presented.wait(3000), "saved view presented");
            shot("saved");
            click("jobPrimary");
            check(until([&] { return p->ready && p->video["path"].toString() == exporter->path; }),
                  "play saved video");
            check(std::abs(p->length - 2) < .1 && std::abs(p->video["fps"].toDouble() - 60) < .1,
                  "decoded saved clip duration and frame rate");
            check(p->applied["scale"].toInt() == 0 && p->applied["fps"].toInt() == 0,
                  "do not reprocess saved copy");
            QTest::keyClick(w, Qt::Key_J, Qt::ControlModifier);
            check(until([&] { return sheet->property("history").toBool(); }), "recent exports");
            shot("history");
            return;
        }
        if (mode == "home") {
            w->resize(780, 525);
            shot("profile-small");
            w->resize(1140, 728);
            QTest::qWait(160);
            click("fps-120");
            if (!p->software)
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
        if (!p->software)
            click("scale-" + h);
        if (f != "0")
            click("engine-" + e);
        click("confirm");
        check(until([&] { return p->ready; }, 17000), "video started");
        qInfo() << "effective" << p->method << p->applied;
        QTest::qWait(780);
        shot("playing");
        if (mode == "scrub") {
            auto bar = item("seek");
            auto pulse = item("playbackPulse");
            auto point = [&](double x) {
                return bar->mapToScene({x * bar->width(), bar->height() / 2}).toPoint();
            };
            auto thumb = [&] { return bar->property("visualPosition").toDouble() * p->length; };
            auto near = [](double a, double b) { return std::abs(a - b) < .14; };
            auto settled = [&](double target) {
                double actual = 0;
                int busy = 1;
                return mpv_get_property(p->handle, "seeking", MPV_FORMAT_FLAG, &busy) >= 0 && !busy &&
                       mpv_get_property(p->handle, "time-pos", MPV_FORMAT_DOUBLE, &actual) >= 0 &&
                       near(actual, target) && near(thumb(), actual) && near(p->position, actual);
            };
            check(!pulse->isVisible(), "no pulse on file load");
            QTest::mouseMove(w, point(.22));
            QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, point(.22), 1);
            QTest::mouseMove(w, point(.64));
            QTest::qWait(50);
            const double dragged = thumb();
            check(near(dragged, .64 * p->length), "drag previews the chosen time");
            QTest::qWait(220);
            check(near(thumb(), dragged), "playback cannot move the held thumb");
            QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, point(.64), 1);
            check(near(p->position, dragged) && near(thumb(), dragged), "release commits immediately");
            const auto deadline = p->position + .08;
            bool bounced = false;
            QObject observer;
            QObject::connect(p, &Player::progress, &observer, [&] {
                if (p->position < dragged - .14 || thumb() < dragged - .14)
                    bounced = true;
            });
            check(until([&] { return p->position > deadline; }, 6500), "playback resumes after seeking");
            QObject::disconnect(p, nullptr, &observer, nullptr);
            check(!bounced && !pulse->isVisible(), "no return to old time or pause animation");
            key(Qt::Key_Space);
            check(p->paused && pulse->isVisible() && !pulse->property("playing").toBool(), "pause pulse");
            shot("pause-pulse");
            check(until([&] { return !pulse->isVisible(); }, 1200), "pause pulse fades");
            QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, point(.23), 1);
            const double clicked = thumb();
            check(near(clicked, .23 * p->length) && near(p->position, clicked), "click updates while paused");
            check(until([&] { return settled(clicked); }, 6500), "paused frame matches the thumb");
            const double last = p->length * .43;
            p->seek(p->length * .71);
            p->seek(p->length * .16);
            p->seek(last);
            check(near(p->position, last) && near(thumb(), last), "last rapid seek wins immediately");
            check(until([&] { return settled(last); }, 6500), "last seek reaches the decoder");
            click("playPause");
            check(!p->paused && pulse->isVisible() && pulse->property("playing").toBool(), "play pulse");
            shot("play-pulse");
            check(until([&] { return !pulse->isVisible(); }, 1200), "play pulse fades");
            QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, {w->width() / 2, w->height() / 2});
            check(until([&] { return p->paused && pulse->isVisible(); }, 1300), "video click pulse");
            check(until([&] { return !pulse->isVisible(); }, 1200), "pulse clears");
            key(Qt::Key_Space);
            check(until([&] { return !p->paused && !pulse->isVisible(); }, 1400), "space resumes");
            key(Qt::Key_S);
            check(p->paused && !pulse->isVisible(), "opening settings stays quiet");
            key(Qt::Key_Escape);
            check(!p->paused && !pulse->isVisible(), "leaving settings stays quiet");
            return;
        }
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
                      return p->ready && p->method != "off" && p->applied["actualScale"].toInt() == (p->software ? 0 : 1440);
                  }),
                  "both");
            key(Qt::Key_F5);
            check(until([&] { return p->ready && p->applied["fps"].toInt() == 120; }), "next fps");
            key(Qt::Key_F2);
            check(until([&] {
                      return p->ready && p->applied["fps"].toInt() == 0 &&
                             p->applied["actualScale"].toInt() == (p->software ? 0 : 1440);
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
            if (!p->software)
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
