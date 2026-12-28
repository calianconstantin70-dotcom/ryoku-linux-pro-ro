#include "timeline_widget.hpp"
#include "i18n.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace omamotion {

TimelineWidget::TimelineWidget(QWidget *parent) : QWidget(parent) {
    setMinimumHeight(210);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void TimelineWidget::setProject(MotionProject *project) {
    m_project = project;
    updateContentSize();
    update();
}

void TimelineWidget::setCurrentTime(double t) {
    m_timeSec = std::max(0.0, t);
    update();
}

void TimelineWidget::setSelectedLayerId(const QString &id) {
    m_selectedLayerId = id;
    update();
}

void TimelineWidget::setPixelsPerSecond(double pps) {
    m_pps = std::clamp(pps, 25.0, 400.0);
    update();
}

void TimelineWidget::updateContentSize() {
    update();
}

double TimelineWidget::timeToX(double t) const {
    return kHeaderW + (t * m_pps) - m_scrollX;
}

double TimelineWidget::xToTime(double x) const {
    return std::max(0.0, (x - kHeaderW + m_scrollX) / m_pps);
}

int TimelineWidget::rowToY(int row) const {
    return kRulerH + row * kRowH - m_scrollY;
}

int TimelineWidget::yToRow(int y) const {
    if (y < kRulerH) return -1;
    const int row = (y - kRulerH + m_scrollY) / kRowH;
    if (!m_project || row < 0 || row >= m_project->layers.size()) return -1;
    return row;
}

QRectF TimelineWidget::clipRectForRow(int row, const Layer &layer) const {
    const double x1 = timeToX(layer.startTime);
    const double x2 = timeToX(layer.startTime + layer.duration);
    const double y = rowToY(row) + 5;
    return QRectF(x1, y, std::max(10.0, x2 - x1), kRowH - 10);
}

void TimelineWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#0B0E13"));

    if (!m_project) return;

    // Right track area background
    const QRect trackClip(kHeaderW, 0, std::max(0, width() - kHeaderW), height());

    // Ruler background
    p.fillRect(0, 0, width(), kRulerH, QColor("#111722"));
    p.fillRect(0, 0, kHeaderW, kRulerH, QColor("#171E2A"));
    p.setPen(QColor("#293241"));
    p.drawLine(0, kRulerH - 1, width(), kRulerH - 1);
    p.drawLine(kHeaderW, 0, kHeaderW, height());

    // Header label
    QFont sf = font();
    sf.setPointSize(10);
    sf.setBold(true);
    p.setFont(sf);
    p.setPen(QColor("#A7B1C1"));
    p.drawText(QRect(10, 0, kHeaderW - 20, kRulerH), Qt::AlignVCenter | Qt::AlignLeft,
               tr("STRATURI (%1)", "LAYERS (%1)").arg(m_project->layers.size()));

    // Draw time ruler ticks
    p.save();
    p.setClipRect(trackClip);
    const double stepSec = (m_pps < 55) ? 2.0 : (m_pps < 140 ? 1.0 : 0.5);
    const double subStep = stepSec * 0.25;
    const double maxT = std::max(m_project->duration + 2.0, xToTime(width()));

    for (double t = 0.0; t <= maxT; t += subStep) {
        const double x = timeToX(t);
        if (x < kHeaderW || x > width()) continue;
        const bool major = std::abs(std::fmod(t + 1e-4, stepSec)) < 0.01;
        p.setPen(major ? QColor("#3A4658") : QColor("#1E2633"));
        p.drawLine(QPointF(x, major ? kRulerH - 12 : kRulerH - 6), QPointF(x, kRulerH - 1));
        if (major) {
            p.setPen(QColor("#727E90"));
            QFont tf = font();
            tf.setPointSize(9);
            p.setFont(tf);
            p.drawText(QPointF(x + 3, 12), QStringLiteral("%1s").arg(t, 0, 'f', stepSec < 1.0 ? 1 : 0));
        }
    }

    // Beat markers on ruler & faint vertical guides
    for (const auto &bm : m_project->beatMarkers) {
        const double x = timeToX(bm.time);
        if (x < kHeaderW || x > width()) continue;
        p.setPen(QPen(QColor(139, 92, 246, static_cast<int>(50 + bm.strength * 90)), 1, Qt::DotLine));
        p.drawLine(QPointF(x, kRulerH), QPointF(x, height()));
        p.setBrush(QColor("#8B5CF6"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(x, kRulerH - 4), 2.5, 2.5);
    }
    p.restore();

    // Draw layer rows
    for (int row = 0; row < m_project->layers.size(); ++row) {
        const Layer &layer = m_project->layers[row];
        const int y = rowToY(row);
        if (y + kRowH < kRulerH || y > height()) continue;
        const bool selected = (layer.id == m_selectedLayerId);

        // Row background
        p.fillRect(0, y, width(), kRowH, selected ? QColor("#162131") : ((row & 1) ? QColor("#0E131B") : QColor("#0B0E13")));
        p.fillRect(0, y, kHeaderW, kRowH, selected ? QColor("#1B2431") : QColor("#111722"));
        p.setPen(QColor("#1E2633"));
        p.drawLine(0, y + kRowH - 1, width(), y + kRowH - 1);

        // Color tag bar
        p.fillRect(0, y, 4, kRowH - 1, layer.labelColor);

        // Eye / Lock / Solo mini toggles
        QFont mf = font();
        mf.setPointSize(10);
        p.setFont(mf);

        const QRect eyeR(10, y + 7, 20, 20);
        p.setPen(layer.visible ? QColor("#22c55e") : QColor("#556072"));
        p.drawText(eyeR, Qt::AlignCenter, layer.visible ? QStringLiteral("●") : QStringLiteral("○"));

        const QRect lockR(30, y + 7, 18, 20);
        p.setPen(layer.locked ? QColor("#F59E0B") : QColor("#4B5563"));
        p.drawText(lockR, Qt::AlignCenter, layer.locked ? QStringLiteral("L") : QStringLiteral("·"));

        const QRect soloR(48, y + 7, 18, 20);
        p.setPen(layer.solo ? QColor("#8B5CF6") : QColor("#4B5563"));
        p.drawText(soloR, Qt::AlignCenter, QStringLiteral("S"));

        // Layer name + type badge
        p.setPen(selected ? QColor("#FFFFFF") : QColor("#E7EDF7"));
        QFont nf = font();
        nf.setPointSize(10);
        nf.setBold(selected);
        p.setFont(nf);
        const QString elided = p.fontMetrics().elidedText(layer.name, Qt::ElideRight, kHeaderW - 122);
        p.drawText(QRect(70, y, kHeaderW - 120, kRowH), Qt::AlignVCenter | Qt::AlignLeft, elided);

        // Type chip
        const QRect chipR(kHeaderW - 48, y + 9, 42, 16);
        p.setBrush(QColor(layer.labelColor.red(), layer.labelColor.green(), layer.labelColor.blue(), 42));
        p.setPen(QColor(layer.labelColor.red(), layer.labelColor.green(), layer.labelColor.blue(), 120));
        p.drawRoundedRect(chipR, 3, 3);
        p.setPen(layer.labelColor.lighter(135));
        QFont cf = font();
        cf.setPointSize(8);
        p.setFont(cf);
        p.drawText(chipR, Qt::AlignCenter, layerTypeLabel(layer.type).left(5).toUpper());

        // Clip bar
        p.save();
        p.setClipRect(trackClip);
        const QRectF clip = clipRectForRow(row, layer);
        QColor fill = layer.labelColor;
        fill.setAlpha(selected ? 115 : 70);
        p.setBrush(fill);
        p.setPen(QPen(selected ? QColor("#E7EDF7") : layer.labelColor, selected ? 1.5 : 1.0));
        p.drawRoundedRect(clip, 4, 4);

        // Trim handles
        p.fillRect(QRectF(clip.left(), clip.top() + 3, 4, clip.height() - 6), layer.labelColor.lighter(135));
        p.fillRect(QRectF(clip.right() - 4, clip.top() + 3, 4, clip.height() - 6), layer.labelColor.lighter(135));

        // Audio waveform inside clip
        if (layer.type == LayerType::Audio && !layer.audioWaveform.isEmpty()) {
            p.setPen(QColor(231, 237, 247, 175));
            const int n = layer.audioWaveform.size();
            const double midY = clip.center().y();
            const double maxAmp = clip.height() * 0.42;
            const int stepPx = 2;
            for (double px = clip.left() + 6; px < clip.right() - 6; px += stepPx) {
                const double frac = (px - clip.left()) / std::max(1.0, clip.width());
                const int idx = std::clamp(static_cast<int>(frac * n), 0, n - 1);
                const double amp = layer.audioWaveform[idx] * maxAmp;
                p.drawLine(QPointF(px, midY - amp), QPointF(px, midY + amp));
            }
        }

        // Clip title text top-aligned inside bar so diamonds never overlap text
        if (clip.width() > 60 && layer.type != LayerType::Audio) {
            p.setPen(QColor("#E7EDF7"));
            QFont lf = font();
            lf.setPointSize(8);
            p.setFont(lf);
            p.drawText(clip.adjusted(8, 1, -8, -10), Qt::AlignTop | Qt::AlignLeft, layer.name);
        }

        // Keyframe diamonds ◆ along lower lane of clip bar
        const auto kTimes = layer.allKeyframeTimes();
        for (double kt : kTimes) {
            const double kx = timeToX(kt);
            const double ky = clip.bottom() - 6.0;
            const bool atPlayhead = std::abs(kt - m_timeSec) < 0.04;
            QPolygonF diamond;
            diamond << QPointF(kx, ky - 4.5) << QPointF(kx + 4.5, ky) << QPointF(kx, ky + 4.5) << QPointF(kx - 4.5, ky);
            p.setBrush(atPlayhead ? QColor("#22c55e") : QColor("#FDE047"));
            p.setPen(QColor("#0B0E13"));
            p.drawPolygon(diamond);
        }
        p.restore();
    }

    // Playhead line
    const double px = timeToX(m_timeSec);
    if (px >= kHeaderW && px <= width()) {
        p.setPen(QPen(QColor("#EF4444"), 1.5));
        p.drawLine(QPointF(px, 0), QPointF(px, height()));
        QPolygonF head;
        head << QPointF(px - 6, 0) << QPointF(px + 6, 0) << QPointF(px + 6, 8)
             << QPointF(px, 14) << QPointF(px - 6, 8);
        p.setBrush(QColor("#EF4444"));
        p.setPen(Qt::NoPen);
        p.drawPolygon(head);
    }

    // Re-draw header separator cleanly
    p.setPen(QColor("#293241"));
    p.drawLine(kHeaderW, 0, kHeaderW, height());
}

void TimelineWidget::mousePressEvent(QMouseEvent *event) {
    if (!m_project) return;
    const QPointF pos = event->position();

    // Ruler scrub
    if (pos.y() < kRulerH && pos.x() >= kHeaderW) {
        m_dragMode = DragMode::Scrub;
        emit timeChanged(std::clamp(xToTime(pos.x()), 0.0, m_project->duration));
        return;
    }

    const int row = yToRow(static_cast<int>(pos.y()));
    if (row < 0) return;

    Layer &layer = m_project->layers[row];
    m_selectedLayerId = layer.id;
    emit layerSelected(layer.id);

    // Header mini toggles
    if (pos.x() < kHeaderW) {
        const int y = rowToY(row);
        if (QRect(8, y + 4, 22, 26).contains(pos.toPoint())) {
            layer.visible = !layer.visible;
            emit layerVisibilityToggled(layer.id);
            emit projectModified(true);
            update();
            return;
        }
        if (QRect(30, y + 4, 18, 26).contains(pos.toPoint())) {
            layer.locked = !layer.locked;
            emit projectModified(true);
            update();
            return;
        }
        if (QRect(48, y + 4, 18, 26).contains(pos.toPoint())) {
            layer.solo = !layer.solo;
            emit projectModified(true);
            update();
            return;
        }
        update();
        return;
    }

    // Check if user clicked on a keyframe diamond -> jump playhead there!
    const auto kTimes = layer.allKeyframeTimes();
    for (double kt : kTimes) {
        if (std::abs(timeToX(kt) - pos.x()) <= 7.0) {
            emit timeChanged(kt);
            return;
        }
    }

    // Clip drag / trim
    if (!layer.locked) {
        const QRectF clip = clipRectForRow(row, layer);
        if (clip.contains(pos)) {
            m_dragRow = row;
            m_dragStartX = pos.x();
            m_origStart = layer.startTime;
            m_origDur = layer.duration;
            if (pos.x() - clip.left() <= 8.0) m_dragMode = DragMode::TrimLeft;
            else if (clip.right() - pos.x() <= 8.0) m_dragMode = DragMode::TrimRight;
            else m_dragMode = DragMode::MoveClip;
            return;
        }
    }

    // Otherwise scrub playhead to clicked position
    m_dragMode = DragMode::Scrub;
    emit timeChanged(std::clamp(xToTime(pos.x()), 0.0, m_project->duration));
}

void TimelineWidget::mouseMoveEvent(QMouseEvent *event) {
    if (!m_project) return;
    const QPointF pos = event->position();

    if (m_dragMode == DragMode::Scrub) {
        emit timeChanged(std::clamp(xToTime(pos.x()), 0.0, m_project->duration));
        return;
    }
    if (m_dragRow >= 0 && m_dragRow < m_project->layers.size()) {
        Layer &layer = m_project->layers[m_dragRow];
        const double dt = (pos.x() - m_dragStartX) / m_pps;
        if (m_dragMode == DragMode::MoveClip) {
            layer.startTime = std::max(0.0, m_origStart + dt);
            emit projectModified(false);
            update();
        } else if (m_dragMode == DragMode::TrimLeft) {
            const double newStart = std::clamp(m_origStart + dt, 0.0, m_origStart + m_origDur - 0.15);
            layer.duration = (m_origStart + m_origDur) - newStart;
            layer.startTime = newStart;
            emit projectModified(false);
            update();
        } else if (m_dragMode == DragMode::TrimRight) {
            layer.duration = std::max(0.15, m_origDur + dt);
            emit projectModified(false);
            update();
        }
        return;
    }

    // Hover cursor feedback on clip edges
    const int row = yToRow(static_cast<int>(pos.y()));
    if (row >= 0 && pos.x() >= kHeaderW) {
        const QRectF clip = clipRectForRow(row, m_project->layers[row]);
        if (clip.contains(pos) && (pos.x() - clip.left() <= 8.0 || clip.right() - pos.x() <= 8.0)) {
            setCursor(Qt::SizeHorCursor);
            return;
        }
    }
    unsetCursor();
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent *) {
    if (m_dragMode == DragMode::MoveClip || m_dragMode == DragMode::TrimLeft || m_dragMode == DragMode::TrimRight) {
        emit projectModified(true);
    }
    m_dragMode = DragMode::None;
    m_dragRow = -1;
}

void TimelineWidget::wheelEvent(QWheelEvent *event) {
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        setPixelsPerSecond(m_pps * (event->angleDelta().y() > 0 ? 1.15 : 0.87));
        event->accept();
        return;
    }
    if (event->angleDelta().x() != 0) {
        m_scrollX = std::max(0.0, m_scrollX - event->angleDelta().x() * 0.6);
        update();
    } else if (event->modifiers().testFlag(Qt::ShiftModifier)) {
        m_scrollX = std::max(0.0, m_scrollX - event->angleDelta().y() * 0.6);
        update();
    } else {
        m_scrollY = std::max(0, m_scrollY - event->angleDelta().y() / 4);
        update();
    }
}

} // namespace omamotion
