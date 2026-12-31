#include "timeline_widget.hpp"
#include "i18n.hpp"

#include <QIcon>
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
    const double y = rowToY(row) + 4;
    return QRectF(x1, y, std::max(10.0, x2 - x1), kRowH - 8);
}

void TimelineWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#0B0E13"));

    if (!m_project) return;

    const QRect trackClip(kHeaderW, 0, std::max(0, width() - kHeaderW), height());

    // Ruler
    p.fillRect(0, 0, width(), kRulerH, QColor("#111722"));
    p.fillRect(0, 0, kHeaderW, kRulerH, QColor("#171E2A"));
    p.setPen(QColor("#293241"));
    p.drawLine(0, kRulerH - 1, width(), kRulerH - 1);

    QFont sf = font();
    sf.setPixelSize(10);
    sf.setBold(true);
    p.setFont(sf);
    p.setPen(QColor("#A7B1C1"));
    p.drawText(QRect(12, 0, kHeaderW - 20, kRulerH), Qt::AlignVCenter | Qt::AlignLeft,
               tr("CRONOLOGIE • STRATURI (%1)", "TIMELINE • LAYERS (%1)").arg(m_project->layers.size()));

    // Ruler ticks
    p.save();
    p.setClipRect(trackClip);
    const double stepSec = (m_pps < 55) ? 2.0 : (m_pps < 140 ? 1.0 : 0.5);
    const double subStep = stepSec * 0.25;
    const double maxT = std::max(m_project->duration + 2.0, xToTime(width()));

    for (double t = 0.0; t <= maxT; t += subStep) {
        const double x = timeToX(t);
        if (x < kHeaderW || x > width()) continue;
        const bool major = std::abs(std::fmod(t + 1e-4, stepSec)) < 0.01;
        p.setPen(major ? QColor("#3A4658") : QColor("#1C2432"));
        p.drawLine(QPointF(x, major ? kRulerH - 12 : kRulerH - 6), QPointF(x, kRulerH - 1));
        if (major) {
            p.setPen(QColor("#7D8A9E"));
            QFont tf = font();
            tf.setPixelSize(9);
            p.setFont(tf);
            p.drawText(QPointF(x + 3, 12), QStringLiteral("%1s").arg(t, 0, 'f', stepSec < 1.0 ? 1 : 0));
        }
    }

    // Beat markers
    for (const auto &bm : m_project->beatMarkers) {
        const double x = timeToX(bm.time);
        if (x < kHeaderW || x > width()) continue;
        p.setPen(QPen(QColor(139, 92, 246, static_cast<int>(40 + bm.strength * 75)), 1, Qt::DotLine));
        p.drawLine(QPointF(x, kRulerH), QPointF(x, height()));
        p.setBrush(QColor("#8B5CF6"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(x, kRulerH - 4), 2.3, 2.3);
    }
    p.restore();

    const QIcon eyeOn(QStringLiteral(":/icons/icon_eye.svg"));
    const QIcon eyeOff(QStringLiteral(":/icons/icon_eye_off.svg"));
    const QIcon lockOn(QStringLiteral(":/icons/icon_lock.svg"));
    const QIcon lockOff(QStringLiteral(":/icons/icon_unlock.svg"));
    const QIcon soloOn(QStringLiteral(":/icons/icon_solo.svg"));
    const QIcon soloOff(QStringLiteral(":/icons/icon_solo_off.svg"));

    // Layer rows
    for (int row = 0; row < m_project->layers.size(); ++row) {
        const Layer &layer = m_project->layers[row];
        const int y = rowToY(row);
        if (y + kRowH < kRulerH || y > height()) continue;
        const bool selected = (layer.id == m_selectedLayerId);

        p.fillRect(0, y, width(), kRowH, selected ? QColor("#151F2E") : ((row & 1) ? QColor("#0E131B") : QColor("#0B0E13")));
        p.fillRect(0, y, kHeaderW, kRowH, selected ? QColor("#1B2637") : QColor("#111722"));
        p.setPen(QColor("#1E2633"));
        p.drawLine(0, y + kRowH - 1, width(), y + kRowH - 1);

        // Color stripe
        p.fillRect(0, y, 4, kRowH - 1, layer.labelColor);

        // SVG toggle icons
        (layer.visible ? eyeOn : eyeOff).paint(&p, QRect(10, y + 9, 14, 14));
        (layer.locked ? lockOn : lockOff).paint(&p, QRect(30, y + 9, 14, 14));
        (layer.solo ? soloOn : soloOff).paint(&p, QRect(50, y + 9, 14, 14));

        // Layer name
        p.setPen(selected ? QColor("#FFFFFF") : (layer.visible ? QColor("#E7EDF7") : QColor("#64748B")));
        QFont nf = font();
        nf.setPixelSize(11);
        nf.setBold(selected);
        p.setFont(nf);
        const QString elided = p.fontMetrics().elidedText(layer.name, Qt::ElideRight, kHeaderW - 126);
        p.drawText(QRect(70, y, kHeaderW - 124, kRowH), Qt::AlignVCenter | Qt::AlignLeft, elided);

        // Type chip
        const QRect chipR(kHeaderW - 50, y + 8, 43, 16);
        p.setBrush(QColor(layer.labelColor.red(), layer.labelColor.green(), layer.labelColor.blue(), 42));
        p.setPen(QColor(layer.labelColor.red(), layer.labelColor.green(), layer.labelColor.blue(), 130));
        p.drawRoundedRect(chipR, 3, 3);
        p.setPen(layer.labelColor.lighter(135));
        QFont cf = font();
        cf.setPixelSize(8);
        cf.setBold(true);
        p.setFont(cf);
        p.drawText(chipR, Qt::AlignCenter, layerTypeLabel(layer.type).left(5).toUpper());

        // Clip bar
        p.save();
        p.setClipRect(trackClip);
        const QRectF clip = clipRectForRow(row, layer);
        QColor fill = layer.labelColor;
        fill.setAlpha(selected ? 110 : 62);
        p.setBrush(fill);
        p.setPen(QPen(selected ? QColor("#E7EDF7") : layer.labelColor, selected ? 1.5 : 1.0));
        p.drawRoundedRect(clip, 4, 4);

        // Subtle horizontal divider separating title lane from keyframe diamond lane
        if (layer.type != LayerType::Audio) {
            p.setPen(QColor(11, 14, 19, 95));
            p.drawLine(QPointF(clip.left() + 5, clip.bottom() - 10),
                       QPointF(clip.right() - 5, clip.bottom() - 10));
        }

        // Trim handles
        p.fillRect(QRectF(clip.left(), clip.top() + 3, 4, clip.height() - 6), layer.labelColor.lighter(135));
        p.fillRect(QRectF(clip.right() - 4, clip.top() + 3, 4, clip.height() - 6), layer.labelColor.lighter(135));

        // Audio waveform
        if (layer.type == LayerType::Audio && !layer.audioWaveform.isEmpty()) {
            p.setPen(QColor(231, 237, 247, 175));
            const int n = layer.audioWaveform.size();
            const double midY = clip.center().y();
            const double maxAmp = clip.height() * 0.42;
            for (double px = clip.left() + 6; px < clip.right() - 6; px += 2.0) {
                const double frac = (px - clip.left()) / std::max(1.0, clip.width());
                const int idx = std::clamp(static_cast<int>(frac * n), 0, n - 1);
                const double amp = layer.audioWaveform[idx] * maxAmp;
                p.drawLine(QPointF(px, midY - amp), QPointF(px, midY + amp));
            }
        }

        // Clip title strictly in upper lane (zero collision with keyframe diamonds!)
        if (clip.width() > 64 && layer.type != LayerType::Audio) {
            p.setPen(QColor("#F1F5F9"));
            QFont lf = font();
            lf.setPixelSize(9);
            lf.setBold(true);
            p.setFont(lf);
            const QRectF titleRect = clip.adjusted(9, 1, -9, -11);
            const QString ct = p.fontMetrics().elidedText(layer.name, Qt::ElideRight, static_cast<int>(titleRect.width()));
            p.drawText(titleRect, Qt::AlignVCenter | Qt::AlignLeft, ct);
        }

        // Keyframe diamonds strictly on lower lane
        const auto kTimes = layer.allKeyframeTimes();
        for (double kt : kTimes) {
            const double drawT = (m_dragMode == DragMode::MoveKeyframe && row == m_dragRow && std::abs(kt - m_dragKfOrigTime) < 0.02)
                                     ? m_dragKfCurTime
                                     : kt;
            const double kx = timeToX(drawT);
            const double ky = clip.bottom() - 5.0;
            const bool atPlayhead = std::abs(drawT - m_timeSec) < 0.04;
            QPolygonF diamond;
            diamond << QPointF(kx, ky - 4.0) << QPointF(kx + 4.0, ky)
                    << QPointF(kx, ky + 4.0) << QPointF(kx - 4.0, ky);
            p.setBrush(atPlayhead ? QColor("#22c55e") : QColor("#FDE047"));
            p.setPen(QColor("#0B0E13"));
            p.drawPolygon(diamond);
        }
        p.restore();
    }

    // Playhead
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

    // Header separator
    p.setPen(QColor("#293241"));
    p.drawLine(kHeaderW, 0, kHeaderW, height());
}

void TimelineWidget::mousePressEvent(QMouseEvent *event) {
    if (!m_project) return;
    const QPointF pos = event->position();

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

    if (pos.x() < kHeaderW) {
        const int y = rowToY(row);
        if (QRect(8, y + 6, 18, 26).contains(pos.toPoint())) {
            emit layerFlagToggled(layer.id, LayerFlag::Visible);
            return;
        }
        if (QRect(28, y + 6, 18, 26).contains(pos.toPoint())) {
            emit layerFlagToggled(layer.id, LayerFlag::Locked);
            return;
        }
        if (QRect(48, y + 6, 18, 26).contains(pos.toPoint())) {
            emit layerFlagToggled(layer.id, LayerFlag::Solo);
            return;
        }
        update();
        return;
    }

    // Keyframe click / drag on lower lane
    if (!layer.locked) {
        const QRectF clip = clipRectForRow(row, layer);
        if (pos.y() >= clip.bottom() - 12.0 && pos.y() <= clip.bottom() + 2.0) {
            const auto kTimes = layer.allKeyframeTimes();
            for (double kt : kTimes) {
                if (std::abs(timeToX(kt) - pos.x()) <= 7.0) {
                    m_dragMode = DragMode::MoveKeyframe;
                    m_dragRow = row;
                    m_dragKfOrigTime = kt;
                    m_dragKfCurTime = kt;
                    emit timeChanged(kt);
                    return;
                }
            }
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
    if (m_dragMode == DragMode::MoveKeyframe && m_dragRow >= 0 && m_dragRow < m_project->layers.size()) {
        m_dragKfCurTime = std::clamp(xToTime(pos.x()), 0.0, m_project->duration);
        update();
        return;
    }
    if (m_dragRow >= 0 && m_dragRow < m_project->layers.size()) {
        Layer &layer = m_project->layers[m_dragRow];
        const double dt = (pos.x() - m_dragStartX) / m_pps;
        if (m_dragMode == DragMode::MoveClip) {
            layer.startTime = std::max(0.0, m_origStart + dt);
            emit clipTimingPreview(layer.id);
            update();
        } else if (m_dragMode == DragMode::TrimLeft) {
            const double newStart = std::clamp(m_origStart + dt, 0.0, m_origStart + m_origDur - 0.15);
            layer.duration = (m_origStart + m_origDur) - newStart;
            layer.startTime = newStart;
            emit clipTimingPreview(layer.id);
            update();
        } else if (m_dragMode == DragMode::TrimRight) {
            layer.duration = std::max(0.15, m_origDur + dt);
            emit clipTimingPreview(layer.id);
            update();
        }
        return;
    }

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
    if (m_project && m_dragRow >= 0 && m_dragRow < m_project->layers.size()) {
        const Layer &l = m_project->layers[m_dragRow];
        if (m_dragMode == DragMode::MoveClip || m_dragMode == DragMode::TrimLeft || m_dragMode == DragMode::TrimRight) {
            if (std::abs(l.startTime - m_origStart) > 1e-4 || std::abs(l.duration - m_origDur) > 1e-4) {
                emit clipTimingCommitted(l.id, m_origStart, m_origDur, l.startTime, l.duration);
            }
        } else if (m_dragMode == DragMode::MoveKeyframe) {
            if (std::abs(m_dragKfCurTime - m_dragKfOrigTime) > 0.015) {
                emit keyframeMoveCommitted(l.id, m_dragKfOrigTime, m_dragKfCurTime);
            }
        }
    }
    m_dragMode = DragMode::None;
    m_dragRow = -1;
    update();
}

void TimelineWidget::wheelEvent(QWheelEvent *event) {
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        setPixelsPerSecond(m_pps * (event->angleDelta().y() > 0 ? 1.15 : 0.87));
        event->accept();
        return;
    }
    if (event->angleDelta().x() != 0 || event->modifiers().testFlag(Qt::ShiftModifier)) {
        const int d = (event->angleDelta().x() != 0) ? event->angleDelta().x() : event->angleDelta().y();
        m_scrollX = std::max(0.0, m_scrollX - d * 0.6);
        update();
    } else {
        m_scrollY = std::max(0, m_scrollY - event->angleDelta().y() / 4);
        update();
    }
}

} // namespace omamotion
