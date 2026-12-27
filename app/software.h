#pragma once
#include "player.h"
#include <QImage>
#include <QQuickPaintedItem>
#include <mpv/render.h>

// Same QML contract as the OpenGL surface. Used for basic drivers / remote desktops.
class SoftwareSurface : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int targetHeight MEMBER heightHint NOTIFY hintChanged)
    Q_PROPERTY(double videoRatio MEMBER ratio NOTIFY hintChanged)

  public:
    SoftwareSurface();
    ~SoftwareSurface() override;
    void paint(QPainter *painter) override;

  signals:
    void hintChanged();
  private:
    mpv_render_context *ctx = nullptr;
    int heightHint = 0;
    double ratio = 1.;
    QImage frame;
};

bool canRenderOpenGL();
