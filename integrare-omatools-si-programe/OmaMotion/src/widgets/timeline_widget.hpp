#pragma once

#include "model.hpp"
#include <QWidget>

namespace omamotion {

class TimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget *parent = nullptr);

    void setProject(MotionProject *project);
    void setCurrentTime(double t);
    void setSelectedLayerId(const QString &id);
    void setPixelsPerSecond(double pps);
    double pixelsPerSecond() const { return m_pps; }

signals:
    void timeChanged(double t);
    void layerSelected(const QString &id);
    void clipTimingPreview(const QString &id);
    void clipTimingCommitted(const QString &id, double oldStart, double oldDur, double newStart, double newDur);
    void layerFlagToggled(const QString &id, LayerFlag flag);
    void keyframeMoveCommitted(const QString &id, double oldTime, double newTime);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    enum class DragMode { None, Scrub, MoveClip, TrimLeft, TrimRight, MoveKeyframe };

    double timeToX(double t) const;
    double xToTime(double x) const;
    int rowToY(int row) const;
    int yToRow(int y) const;
    QRectF clipRectForRow(int row, const Layer &layer) const;

    MotionProject *m_project = nullptr;
    double m_timeSec = 0.0;
    QString m_selectedLayerId;
    double m_pps = 110.0;
    double m_scrollX = 0.0;
    int m_scrollY = 0;

    static constexpr int kHeaderW = 248;
    static constexpr int kRulerH = 26;
    static constexpr int kRowH = 33;

    DragMode m_dragMode = DragMode::None;
    int m_dragRow = -1;
    double m_dragStartX = 0.0;
    double m_origStart = 0.0;
    double m_origDur = 0.0;
    double m_dragKfOrigTime = 0.0;
    double m_dragKfCurTime = 0.0;
};

} // namespace omamotion
