#pragma once

#include "model.hpp"
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QPainter>
#include <QString>

namespace omamotion {

class Compositor {
public:
    Compositor();
    ~Compositor();

    void clearCaches();
    QImage renderFrame(const MotionProject &project, double timeSec,
                       int outWidth = -1, int outHeight = -1,
                       bool transparentBg = false);

    // Returnează dreptunghiul de bază (în coordonatele compoziției, centrat la 0,0) pentru gizmo / hit-test
    QRectF layerLocalBounds(const Layer &layer) const;
    QTransform layerTransform(const Layer &layer, double timeSec) const;
    QString hitTestLayer(const MotionProject &project, double timeSec, const QPointF &compPos) const;

    static QPainter::CompositionMode toQtBlendMode(BlendMode mode);

private:
    QImage getImageLayerBitmap(const Layer &layer);
    QImage getVideoFrameBitmap(const Layer &layer, double localSec, int targetW, int targetH);
    QImage renderLayerContent(const Layer &layer, double timeSec, double scaleFactor, bool *outHasBounds = nullptr);
    QImage renderTextLayer(const Layer &layer, double timeSec);
    QImage renderShapeLayer(const Layer &layer);
    void applyLayerMask(QImage &img, const MaskSettings &mask) const;

    QHash<QString, QImage> m_imageCache;
    QHash<QString, QImage> m_bgRemovedCache;
    QHash<QString, QImage> m_videoFrameCache;
    QMutex m_cacheMutex;
};

} // namespace omamotion
