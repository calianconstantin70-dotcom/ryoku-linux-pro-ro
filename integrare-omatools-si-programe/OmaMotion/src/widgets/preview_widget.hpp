#pragma once

#include "compositor.hpp"
#include "model.hpp"

#include <QElapsedTimer>
#include <QWidget>

namespace omamotion {

class PreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit PreviewWidget(Compositor *compositor, QWidget *parent = nullptr);

    void setProject(MotionProject *project);
    void setCurrentTime(double t);
    void setSelectedLayerId(const QString &id);
    void setShowGuides(bool on);
    void setShowSafeArea(bool on);
    void setShowAlphaChecker(bool on);
    void setZoom(double z);
    void fitToWindow();
    void refreshFrame();

    double zoom() const { return m_zoom; }

signals:
    void layerSelected(const QString &id);
    void layerDragStarted(const QString &id);
    void layerMoved(const QString &id, double newX, double newY, bool commitUndo);
    void zoomChanged(double z);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QRectF compositionRectOnWidget() const;
    QPointF widgetToComp(const QPointF &wp) const;

    Compositor *m_compositor = nullptr;
    MotionProject *m_project = nullptr;
    double m_timeSec = 0.0;
    QString m_selectedLayerId;
    bool m_showGuides = true;
    bool m_showSafeArea = true;
    bool m_showAlphaChecker = false;
    double m_zoom = 1.0;
    bool m_fitMode = true;
    QPointF m_pan{0.0, 0.0};

    bool m_draggingLayer = false;
    bool m_panning = false;
    QPointF m_dragStartWidget;
    QPointF m_dragStartLayerPos;
    QPointF m_dragStartPan;

    QImage m_cachedFrame;
    double m_lastRenderMs = 0.0;
    double m_displayFps = 60.0;
    QElapsedTimer m_fpsTimer;
};

} // namespace omamotion
