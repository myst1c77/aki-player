#include "surface.h"
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <mpv/render_gl.h>

Player *Surface::backend = nullptr;
namespace {
void *glAddress(void *, const char *name) {
    return reinterpret_cast<void *>(QOpenGLContext::currentContext()->getProcAddress(name));
}
class VideoRenderer final : public QQuickFramebufferObject::Renderer {
    mpv_render_context *ctx = nullptr;
    Player *core;
    QSize target;

  public:
    explicit VideoRenderer(Player *p) : core(p) {
        mpv_opengl_init_params gl{glAddress, nullptr};
        mpv_render_param options[] = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
            {MPV_RENDER_PARAM_INVALID, nullptr}};
        int code = mpv_render_context_create(&ctx, core->handle, options);
        if (code < 0)
            qWarning() << "libmpv OpenGL" << mpv_error_string(code);
        if (ctx)
            mpv_render_context_set_update_callback(
                ctx, [](void *ptr) { emit static_cast<Player *>(ptr)->paintNeeded(); }, core);
        QMetaObject::invokeMethod(
            core, [p, code] { p->reportRenderer(code >= 0); }, Qt::QueuedConnection);
    }
    ~VideoRenderer() override {
        if (ctx) {
            mpv_render_context_set_update_callback(ctx, nullptr, nullptr);
            mpv_render_context_free(ctx);
        }
    }
    void synchronize(QQuickFramebufferObject *object) override {
        const auto item = static_cast<Surface *>(object);
        QSize newSize = item->size().toSize() * item->window()->effectiveDevicePixelRatio();
        const int maxH = item->targetHeight();
        if (maxH > 0) {
            double ratio = qBound(.1, item->videoRatio(), 10.);
            double height = std::min(double(maxH), maxH * 16. / (9. * ratio));
            newSize = QSize(qRound(height * ratio / 2) * 2, qRound(height / 2) * 2);
        }
        if (newSize != target) {
            target = newSize;
            invalidateFramebufferObject();
        }
    }
    QOpenGLFramebufferObject *createFramebufferObject(const QSize &s) override {
        const QSize size = target.isValid() ? target : s;
        if (qEnvironmentVariableIsSet("AKI_TRACE"))
            qInfo() << "FBO" << size;
        QOpenGLFramebufferObjectFormat format;
        format.setInternalTextureFormat(GL_RGBA8);
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        return new QOpenGLFramebufferObject(size, format);
    }
    void render() override {
        auto fbo = framebufferObject();
        QQuickOpenGLUtils::resetOpenGLState();
        const int id = int(fbo->handle());
        if (ctx) {
            auto flags = mpv_render_context_update(ctx);
            if (flags & MPV_RENDER_UPDATE_FRAME)
                core->frames++;
            mpv_opengl_fbo fb{id, fbo->width(), fbo->height(), GL_RGBA8};
            int flip = 0;
            mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &fb},
                                         {MPV_RENDER_PARAM_FLIP_Y, &flip},
                                         {MPV_RENDER_PARAM_INVALID, nullptr}};
            mpv_render_context_render(ctx, params);
        } else {
            auto f = QOpenGLContext::currentContext()->functions();
            f->glClearColor(0, 0, 0, 1);
            f->glClear(GL_COLOR_BUFFER_BIT);
        }
        QQuickOpenGLUtils::resetOpenGLState();
    }
};
} // namespace
Surface::Surface() {
    setTextureFollowsItemSize(false);
    connect(backend, &Player::paintNeeded, this, [this] { update(); }, Qt::QueuedConnection);
}
QQuickFramebufferObject::Renderer *Surface::createRenderer() const {
    return new VideoRenderer(backend);
}
