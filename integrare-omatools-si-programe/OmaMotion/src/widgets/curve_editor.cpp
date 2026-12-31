#include "curve_editor.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace omamotion {

CurveEditorWidget::CurveEditorWidget(QWidget *parent) : QWidget(parent) {
    setMinimumSize(220, 122);
    setMaximumHeight(126);
    setMouseTracking(true);
}

void CurveEditorWidget::setEasing(EasingType type, double c1x, double c1y, double c2x, double c2y) {
    m_type = type;
    switch (type) {
    case EasingType::Linear:
        m_c1x = 0.25; m_c1y = 0.25; m_c2x = 0.75; m_c2y = 0.75;
        break;
    case EasingType::EaseIn:
        m_c1x = 0.42; m_c1y = 0.0; m_c2x = 1.0; m_c2y = 1.0;
        break;
    case EasingType::EaseOut:
        m_c1x = 0.0; m_c1y = 0.0; m_c2x = 0.58; m_c2y = 1.0;
        break;
    case EasingType::EasyEase:
        m_c1x = 0.42; m_c1y = 0.0; m_c2x = 0.58; m_c2y = 1.0;
        break;
    case EasingType::CubicBezier:
        m_c1x = std::clamp(c1x, 0.0, 1.0);
        m_c1y = std::clamp(c1y, -0.35, 1.35);
        m_c2x = std::clamp(c2x, 0.0, 1.0);
        m_c2y = std::clamp(c2y, -0.35, 1.35);
        break;
    }
    update();
}

QRectF CurveEditorWidget::plotRect() const {
    return QRectF(18, 16, std::max(40, width() - 36), std::max(48, height() - 48));
}

QPointF CurveEditorWidget::normToWidget(double x, double y) const {
    const QRectF r = plotRect();
    return QPointF(r.left() + x * r.width(), r.bottom() - y * r.height());
}

QPointF CurveEditorWidget::widgetToNorm(const QPointF &p) const {
    const QRectF r = plotRect();
    return QPointF(std::clamp((p.x() - r.left()) / std::max(1.0, r.width()), 0.0, 1.0),
                   std::clamp((r.bottom() - p.y()) / std::max(1.0, r.height()), -0.35, 1.35));
}

void CurveEditorWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#0B0E13"));

    const QRectF r = plotRect();
    p.setPen(QColor("#293241"));
    p.setBrush(QColor("#0F1520"));
    p.drawRoundedRect(r, 4, 4);

    // Subtle 4x4 grid
    p.setPen(QPen(QColor("#1E2633"), 1, Qt::DotLine));
    for (int i = 1; i < 4; ++i) {
        const double gx = r.left() + r.width() * i / 4.0;
        const double gy = r.top() + r.height() * i / 4.0;
        p.drawLine(QPointF(gx, r.top()), QPointF(gx, r.bottom()));
        p.drawLine(QPointF(r.left(), gy), QPointF(r.right(), gy));
    }

    // Linear diagonal reference
    p.setPen(QPen(QColor(114, 126, 144, 70), 1, Qt::DashLine));
    p.drawLine(normToWidget(0, 0), normToWidget(1, 1));

    const QPointF p0 = normToWidget(0, 0);
    const QPointF p1 = normToWidget(m_c1x, m_c1y);
    const QPointF p2 = normToWidget(m_c2x, m_c2y);
    const QPointF p3 = normToWidget(1, 1);

    // Handle arms
    p.setPen(QPen(QColor("#8B5CF6"), 1.3));
    p.drawLine(p0, p1);
    p.setPen(QPen(QColor("#22c55e"), 1.3));
    p.drawLine(p3, p2);

    // Easing curve
    QPainterPath path;
    path.moveTo(p0);
    const int steps = 44;
    for (int i = 1; i <= steps; ++i) {
        const double u = static_cast<double>(i) / steps;
        const double val = evaluateEasing(u, m_type, m_c1x, m_c1y, m_c2x, m_c2y);
        path.lineTo(normToWidget(u, val));
    }
    p.setPen(QPen(QColor(34, 197, 94, 65), 6.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.setPen(QPen(QColor("#22c55e"), 2.2));
    p.drawPath(path);

    // Endpoints
    p.setBrush(QColor("#E7EDF7"));
    p.setPen(QColor("#0B0E13"));
    p.drawEllipse(p0, 3.5, 3.5);
    p.drawEllipse(p3, 3.5, 3.5);

    // Control handles
    p.setBrush(m_dragHandle == 1 ? QColor("#FDE047") : QColor("#8B5CF6"));
    p.setPen(QPen(QColor("#E7EDF7"), 1.2));
    p.drawEllipse(p1, 5.5, 5.5);

    p.setBrush(m_dragHandle == 2 ? QColor("#FDE047") : QColor("#22c55e"));
    p.drawEllipse(p2, 5.5, 5.5);

    // Readout strictly separated below plot box (>= 12px gap)
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    p.setPen(QColor("#CBD5E1"));
    const QString txt = QStringLiteral("%1  •  (%2, %3, %4, %5)")
                            .arg(easingLabel(m_type))
                            .arg(m_c1x, 0, 'f', 2)
                            .arg(m_c1y, 0, 'f', 2)
                            .arg(m_c2x, 0, 'f', 2)
                            .arg(m_c2y, 0, 'f', 2);
    p.drawText(QRect(8, height() - 18, width() - 16, 16), Qt::AlignCenter, txt);
}

void CurveEditorWidget::mousePressEvent(QMouseEvent *event) {
    const QPointF pos = event->position();
    if (QLineF(pos, normToWidget(m_c1x, m_c1y)).length() <= 14.0) {
        m_dragHandle = 1;
        setCursor(Qt::ClosedHandCursor);
    } else if (QLineF(pos, normToWidget(m_c2x, m_c2y)).length() <= 14.0) {
        m_dragHandle = 2;
        setCursor(Qt::ClosedHandCursor);
    }
    update();
}

void CurveEditorWidget::mouseMoveEvent(QMouseEvent *event) {
    if (m_dragHandle == 0) {
        const QPointF pos = event->position();
        const bool over = (QLineF(pos, normToWidget(m_c1x, m_c1y)).length() <= 14.0) ||
                          (QLineF(pos, normToWidget(m_c2x, m_c2y)).length() <= 14.0);
        if (over) setCursor(Qt::OpenHandCursor);
        else unsetCursor();
        return;
    }
    const QPointF n = widgetToNorm(event->position());
    if (m_dragHandle == 1) {
        m_c1x = n.x();
        m_c1y = n.y();
    } else if (m_dragHandle == 2) {
        m_c2x = n.x();
        m_c2y = n.y();
    }
    m_type = EasingType::CubicBezier;
    update();
    emit curveChanged(m_type, m_c1x, m_c1y, m_c2x, m_c2y);
}

void CurveEditorWidget::mouseReleaseEvent(QMouseEvent *) {
    if (m_dragHandle != 0) {
        m_dragHandle = 0;
        unsetCursor();
        update();
        emit curveCommitted(m_type, m_c1x, m_c1y, m_c2x, m_c2y);
    }
}

} // namespace omamotion
