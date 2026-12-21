#pragma once
#include "player.h"
#include <QQuickFramebufferObject>

class Surface : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(int targetHeight READ targetHeight WRITE setHeightTarget NOTIFY sizeHintChanged)
    Q_PROPERTY(double videoRatio READ videoRatio WRITE setVideoRatio NOTIFY sizeHintChanged)
  public:
    static Player *backend;
    Surface();
    Renderer *createRenderer() const override;
    int targetHeight() const { return heightHint; }
    double videoRatio() const { return ratio; }
    void setHeightTarget(int h) {
        if (h != heightHint) {
            heightHint = h;
            emit sizeHintChanged();
            update();
        }
    }
    void setVideoRatio(double r) {
        if (r != ratio) {
            ratio = r;
            emit sizeHintChanged();
            update();
        }
    }
  signals:
    void sizeHintChanged();

  private:
    int heightHint = 0;
    double ratio = 16. / 9;
};
