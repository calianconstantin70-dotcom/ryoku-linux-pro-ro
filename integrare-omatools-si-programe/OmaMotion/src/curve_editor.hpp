#pragma once

#include "model.hpp"
#include <QWidget>

namespace omamotion {

// Editor interactiv de curbe Cubic Bezier (inspiratie: OmaImage CurveEditor & After Effects Graph Editor)
class CurveEditorWidget : public QWidget {
    Q_OBJECT
public:
    explicit CurveEditorWidget(QWidget *parent = nullptr);

    void setEasing(EasingType type, double c1x = 0.42, double c1y = 0.0,
                   double c2x = 0.58, double c2y = 1.0);
    EasingType easingType() const { return m_type; }
    double c1x() const { return m_c1x; }
    double c1y() const { return m_c1y; }
    double c2x() const { return m_c2x; }
    double c2y() const { return m_c2y; }

signals:
    void curveChanged(EasingType type, double c1x, double c1y, double c2x, double c2y);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF plotRect() const;
    QPointF normToWidget(double x, double y) const;
    QPointF widgetToNorm(const QPointF &p) const;

    EasingType m_type = EasingType::EasyEase;
    double m_c1x = 0.42;
    double m_c1y = 0.0;
    double m_c2x = 0.58;
    double m_c2y = 1.0;
    int m_dragHandle = 0; // 0 none, 1 p1, 2 p2
};

} // namespace omamotion
