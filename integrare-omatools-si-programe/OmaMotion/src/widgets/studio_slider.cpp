#include "studio_slider.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace omamotion {

StudioSlider::StudioSlider(const QString &label, double minVal, double maxVal,
                           double defaultVal, double step, int decimals,
                           const QString &suffix, QWidget *parent)
    : QWidget(parent),
      m_label(label),
      m_suffix(suffix),
      m_min(minVal),
      m_max(std::max(minVal + 1e-6, maxVal)),
      m_value(std::clamp(defaultVal, minVal, maxVal)),
      m_defaultVal(std::clamp(defaultVal, minVal, maxVal)),
      m_step(std::max(0.001, step)),
      m_decimals(std::clamp(decimals, 0, 4)) {
    setFixedHeight(23);
    setMinimumWidth(140);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::WheelFocus);
}

void StudioSlider::setValue(double v, bool emitSignal) {
    const double clamped = std::clamp(v, m_min, m_max);
    if (std::abs(clamped - m_value) < 1e-6) return;
    m_value = clamped;
    update();
    if (emitSignal) emit valueChanged(m_value);
}

void StudioSlider::setLabel(const QString &label) {
    m_label = label;
    update();
}

void StudioSlider::setAccentColor(const QColor &c) {
    if (c.isValid()) {
        m_accent = c;
        update();
    }
}

void StudioSlider::setRange(double minVal, double maxVal) {
    m_min = minVal;
    m_max = std::max(minVal + 1e-6, maxVal);
    m_value = std::clamp(m_value, m_min, m_max);
    update();
}

void StudioSlider::setSuffix(const QString &s) {
    m_suffix = s;
    update();
}

QRectF StudioSlider::trackRect() const {
    return QRectF(4.0, height() - 5.5, std::max(20.0, width() - 8.0), 2.5);
}

double StudioSlider::posToValue(double x) const {
    const QRectF tr = trackRect();
    const double frac = std::clamp((x - tr.left()) / std::max(1.0, tr.width()), 0.0, 1.0);
    const double raw = m_min + frac * (m_max - m_min);
    const double snapped = std::round(raw / m_step) * m_step;
    return std::clamp(snapped, m_min, m_max);
}

void StudioSlider::applyValue(double v, bool commit) {
    const double clamped = std::clamp(v, m_min, m_max);
    const bool changed = std::abs(clamped - m_value) > 1e-6;
    m_value = clamped;
    update();
    if (changed) emit valueChanged(m_value);
    if (commit) emit valueCommitted(m_value);
}

void StudioSlider::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const bool active = m_hovered || m_dragging;
    const QRectF tr = trackRect();
    const double frac = std::clamp((m_value - m_min) / std::max(1e-6, m_max - m_min), 0.0, 1.0);
    const double thumbX = tr.left() + frac * tr.width();

    // Label top-left
    QFont lf = font();
    lf.setPixelSize(11);
    lf.setWeight(active ? QFont::DemiBold : QFont::Normal);
    p.setFont(lf);
    p.setPen(active ? QColor("#E7EDF7") : QColor("#A7B1C1"));
    const QString valStr = QString::number(m_value, 'f', m_decimals) + m_suffix;
    const int valW = p.fontMetrics().horizontalAdvance(valStr) + 12;
    p.drawText(QRectF(4, 1, std::max(20.0, width() - valW - 10.0), 16),
               Qt::AlignLeft | Qt::AlignVCenter,
               p.fontMetrics().elidedText(m_label, Qt::ElideRight, std::max(20, width() - valW - 10)));

    // Numeric value readout top-right (tabular look)
    QFont vf = font();
    vf.setPixelSize(10);
    vf.setBold(true);
    p.setFont(vf);
    const QRectF pill(width() - valW - 2, 1, valW, 15);
    p.setPen(Qt::NoPen);
    p.setBrush(active ? QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 38) : QColor("#0B0E13"));
    p.drawRoundedRect(pill, 3, 3);
    p.setPen(active ? m_accent.lighter(120) : QColor("#CBD5E1"));
    p.drawText(pill, Qt::AlignCenter, valStr);

    // Track groove (hairline)
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#293241"));
    p.drawRoundedRect(tr, 1.2, 1.2);

    // Progress fill (if negative values allowed, fill from zero!)
    double originFrac = 0.0;
    if (m_min < 0.0 && m_max > 0.0) {
        originFrac = (0.0 - m_min) / (m_max - m_min);
    }
    const double ox = tr.left() + originFrac * tr.width();
    const double fx1 = std::min(ox, thumbX);
    const double fx2 = std::max(ox, thumbX);
    if (fx2 - fx1 > 0.5) {
        p.setBrush(m_accent);
        p.drawRoundedRect(QRectF(fx1, tr.top(), fx2 - fx1, tr.height()), 1.2, 1.2);
    }

    // Center tick if bipolar
    if (m_min < 0.0 && m_max > 0.0) {
        p.setPen(QPen(QColor("#4B5563"), 1.0));
        p.drawLine(QPointF(ox, tr.top() - 2.0), QPointF(ox, tr.bottom() + 2.0));
    }

    // Thumb glow on hover/drag
    const QPointF tc(thumbX, tr.center().y());
    if (active) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(m_accent.red(), m_accent.green(), m_accent.blue(), 70));
        p.drawEllipse(tc, 7.5, 7.5);
    }
    p.setPen(QPen(active ? m_accent : QColor("#3A4658"), 1.2));
    p.setBrush(QColor("#E7EDF7"));
    p.drawEllipse(tc, active ? 4.8 : 3.8, active ? 4.8 : 3.8);
}

void StudioSlider::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        emit dragStarted();
        applyValue(posToValue(event->position().x()), false);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void StudioSlider::mouseMoveEvent(QMouseEvent *event) {
    if (m_dragging) {
        applyValue(posToValue(event->position().x()), false);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void StudioSlider::mouseReleaseEvent(QMouseEvent *event) {
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        update();
        emit valueCommitted(m_value);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void StudioSlider::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        emit dragStarted();
        applyValue(m_defaultVal, true);
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void StudioSlider::wheelEvent(QWheelEvent *event) {
    if (!hasFocus()) {
        event->ignore();
        return;
    }
    const double delta = (event->angleDelta().y() > 0) ? m_step : -m_step;
    emit dragStarted();
    applyValue(m_value + delta, true);
    event->accept();
}

void StudioSlider::enterEvent(QEnterEvent *) {
    m_hovered = true;
    update();
}

void StudioSlider::leaveEvent(QEvent *) {
    m_hovered = false;
    update();
}

} // namespace omamotion
