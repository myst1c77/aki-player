#include "software.h"
#include "surface.h"
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QPainter>
#include <QQuickWindow>

bool canRenderOpenGL() {
    QOpenGLContext probe;
    if (!probe.create() || probe.format().version() < QPair(3, 3))
        return false;
    QOffscreenSurface target;
    target.setFormat(probe.format());
    target.create();
    if (!target.isValid() || !probe.makeCurrent(&target))
        return false;
    const auto *glName = probe.functions()->glGetString(GL_RENDERER);
    const QByteArray name = glName ? QByteArray(reinterpret_cast<const char *>(glName)).toLower() : "";
    probe.doneCurrent();
    return !name.isEmpty() && !name.contains("gdi generic") && !name.contains("softpipe") &&
           !name.contains("llvmpipe") && !name.contains("swiftshader");
}

SoftwareSurface::SoftwareSurface() {
    setOpaquePainting(true);
    Player *core = Surface::backend;
    mpv_render_param opts[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_SW)},
        {MPV_RENDER_PARAM_INVALID, nullptr}};
    const int result = mpv_render_context_create(&ctx, core->handle, opts);
    if (result >= 0) {
        connect(core, &Player::paintNeeded, this, [this] { update(); }, Qt::QueuedConnection);
        mpv_render_context_set_update_callback(
            ctx, [](void *ptr) { emit static_cast<Player *>(ptr)->paintNeeded(); }, core);
    }
    QMetaObject::invokeMethod(core, [core, result] { core->reportRenderer(result >= 0); },
                              Qt::QueuedConnection);
}

SoftwareSurface::~SoftwareSurface() {
    if (ctx) {
        mpv_render_context_set_update_callback(ctx, nullptr, nullptr);
        mpv_render_context_free(ctx);
    }
}

void SoftwareSurface::paint(QPainter *painter) {
    if (!ctx || !window() || width() < 1 || height() < 1)
        return;
    QSize pixels = size().toSize() * window()->effectiveDevicePixelRatio();
    if (pixels.width() > 1920 || pixels.height() > 1920)
        pixels.scale(1920, 1920, Qt::KeepAspectRatio);
    if (pixels.isEmpty())
        return;
    if (frame.size() != pixels)
        frame = QImage(pixels, QImage::Format_RGB32);
    if (frame.isNull())
        return;
    if (mpv_render_context_update(ctx) & MPV_RENDER_UPDATE_FRAME)
        Surface::backend->frames++;
    int dims[] = {frame.width(), frame.height()};
    size_t stride = size_t(frame.bytesPerLine());
    mpv_render_param params[] = {{MPV_RENDER_PARAM_SW_SIZE, dims},
                                 {MPV_RENDER_PARAM_SW_FORMAT, const_cast<char *>("bgr0")},
                                 {MPV_RENDER_PARAM_SW_STRIDE, &stride},
                                 {MPV_RENDER_PARAM_SW_POINTER, frame.bits()},
                                 {MPV_RENDER_PARAM_INVALID, nullptr}};
    if (mpv_render_context_render(ctx, params) >= 0) {
        // mpv's bgr0 padding byte is unspecified. RGB32 requires 0xff, including
        // when Qt composites subtitles or grabs the window to a transparent target.
        auto pixels32 = reinterpret_cast<QRgb *>(frame.bits());
        const qsizetype count = frame.sizeInBytes() / qsizetype(sizeof(QRgb));
        for (qsizetype i = 0; i < count; ++i)
            pixels32[i] |= 0xff000000u;
        painter->drawImage(boundingRect(), frame);
    } else
        painter->fillRect(boundingRect(), Qt::black);
}
