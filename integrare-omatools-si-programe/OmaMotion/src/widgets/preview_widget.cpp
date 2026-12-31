#include "preview_widget.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace omamotion {

PreviewWidget::PreviewWidget(Compositor *compositor, QWidget *parent)
    : QWidget(parent), m_compositor(compositor) {
    setMinimumSize(460, 260);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    m_fpsTimer.start();
}

void PreviewWidget::setProject(MotionProject *project) {
    m_project = project;
    refreshFrame();
}

void PreviewWidget::setCurrentTime(double t) {
    m_timeSec = t;
    refreshFrame();
}

void PreviewWidget::setSelectedLayerId(const QString &id) {
    m_selectedLayerId = id;
    update();
}

void PreviewWidget::setShowGuides(bool on) { m_showGuides = on; update(); }
void PreviewWidget::setShowSafeArea(bool on) { m_showSafeArea = on; update(); }
void PreviewWidget::setShowAlphaChecker(bool on) { m_showAlphaChecker = on; refreshFrame(); }

void PreviewWidget::setZoom(double z) {
    m_fitMode = false;
    m_zoom = std::clamp(z, 0.15, 4.0);
    emit zoomChanged(m_zoom);
    update();
}

void PreviewWidget::fitToWindow() {
    m_fitMode = true;
    m_pan = QPointF(0.0, 0.0);
    emit zoomChanged(m_zoom);
    update();
}

void PreviewWidget::refreshFrame() {
    if (!m_project || !m_compositor) return;
    QElapsedTimer timer;
    timer.start();
    const double targetMaxW = 960.0;
    const double scale = std::min(1.0, targetMaxW / std::max(1, m_project->width));
    const int pw = std::max(64, static_cast<int>(std::round(m_project->width * scale)));
    const int ph = std::max(64, static_cast<int>(std::round(m_project->height * scale)));
    m_cachedFrame = m_compositor->renderFrame(*m_project, m_timeSec, pw, ph, m_showAlphaChecker);
    m_lastRenderMs = timer.nsecsElapsed() / 1e6;
    const double dt = m_fpsTimer.restart() / 1000.0;
    if (dt > 0.002 && dt < 0.5) {
        m_displayFps = m_displayFps * 0.8 + (1.0 / dt) * 0.2;
    }
    update();
}

QRectF PreviewWidget::compositionRectOnWidget() const {
    if (!m_project) return rect();
    const double cw = std::max(1, m_project->width);
    const double ch = std::max(1, m_project->height);
    const double pad = 26.0;
    const double fitScale = std::min((width() - pad * 2.0) / cw, (height() - pad * 2.0) / ch);
    const double s = std::max(0.05, m_fitMode ? fitScale : fitScale * m_zoom);
    const double rw = cw * s;
    const double rh = ch * s;
    const double rx = (width() - rw) * 0.5 + m_pan.x();
    const double ry = (height() - rh) * 0.5 + m_pan.y();
    return QRectF(rx, ry, rw, rh);
}

QPointF PreviewWidget::widgetToComp(const QPointF &wp) const {
    if (!m_project) return wp;
    const QRectF r = compositionRectOnWidget();
    return QPointF((wp.x() - r.x()) * m_project->width / std::max(1.0, r.width()),
                   (wp.y() - r.y()) * m_project->height / std::max(1.0, r.height()));
}

void PreviewWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(QStringLiteral("#080B10")));

    // Subtle studio dot matrix background outside composition
    p.setPen(QColor(41, 50, 65, 90));
    for (int y = 16; y < height(); y += 24) {
        for (int x = 16; x < width(); x += 24) {
            p.drawPoint(x, y);
        }
    }

    if (!m_project) return;
    const QRectF dst = compositionRectOnWidget();

    // Soft outer frame shadow
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 120));
    p.drawRect(dst.adjusted(-3, -2, 4, 5));

    if (m_showAlphaChecker) {
        p.save();
        p.setClipRect(dst);
        const int sz = 14;
        for (int y = static_cast<int>(dst.top()); y < dst.bottom(); y += sz) {
            for (int x = static_cast<int>(dst.left()); x < dst.right(); x += sz) {
                const bool odd = (((x - static_cast<int>(dst.left())) / sz) + ((y - static_cast<int>(dst.top())) / sz)) & 1;
                p.fillRect(x, y, sz, sz, odd ? QColor("#1B2431") : QColor("#111722"));
            }
        }
        p.restore();
    }

    if (!m_cachedFrame.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(dst, m_cachedFrame);
    }

    // Hairline composition border
    p.setPen(QPen(QColor("#2F3B4E"), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(dst);

    if (m_showGuides) {
        p.setPen(QPen(QColor(167, 177, 193, 42), 1, Qt::DashLine));
        p.drawLine(QPointF(dst.center().x(), dst.top()), QPointF(dst.center().x(), dst.bottom()));
        p.drawLine(QPointF(dst.left(), dst.center().y()), QPointF(dst.right(), dst.center().y()));
        p.setPen(QPen(QColor(167, 177, 193, 22), 1, Qt::DotLine));
        for (int k = 1; k <= 2; ++k) {
            const double gx = dst.left() + dst.width() * k / 3.0;
            const double gy = dst.top() + dst.height() * k / 3.0;
            p.drawLine(QPointF(gx, dst.top()), QPointF(gx, dst.bottom()));
            p.drawLine(QPointF(dst.left(), gy), QPointF(dst.right(), gy));
        }
    }

    if (m_showSafeArea) {
        p.setPen(QPen(QColor(34, 197, 94, 48), 1, Qt::DotLine));
        p.drawRect(dst.adjusted(dst.width() * 0.05, dst.height() * 0.05, -dst.width() * 0.05, -dst.height() * 0.05));
        p.setPen(QPen(QColor(139, 92, 246, 52), 1, Qt::DotLine));
        p.drawRect(dst.adjusted(dst.width() * 0.10, dst.height() * 0.10, -dst.width() * 0.10, -dst.height() * 0.10));
    }

    // Selection gizmo
    if (!m_selectedLayerId.isEmpty() && m_compositor) {
        if (const Layer *layer = m_project->findLayer(m_selectedLayerId)) {
            if (layer->isActiveAt(m_timeSec) && layer->type != LayerType::Audio && layer->type != LayerType::Effect) {
                const double sx = dst.width() / std::max(1, m_project->width);
                const double sy = dst.height() / std::max(1, m_project->height);
                const QTransform toWidget = m_compositor->layerTransform(*layer, m_timeSec) *
                                             QTransform::fromScale(sx, sy) *
                                             QTransform::fromTranslate(dst.x(), dst.y());
                const QRectF b = m_compositor->layerLocalBounds(*layer);
                if (!b.isEmpty()) {
                    const QPolygonF poly = toWidget.map(QPolygonF(b));
                    p.setPen(QPen(QColor("#22c55e"), 1.5));
                    p.setBrush(Qt::NoBrush);
                    p.drawPolygon(poly);
                    p.setBrush(QColor("#0B0E13"));
                    for (int i = 0; i < 4; ++i) {
                        p.drawRect(QRectF(poly[i].x() - 4, poly[i].y() - 4, 8, 8));
                    }
                    const QPointF ctr = toWidget.map(QPointF(0, 0));
                    p.setPen(QPen(QColor("#8B5CF6"), 1.5));
                    p.drawEllipse(ctr, 5, 5);
                    p.drawLine(ctr + QPointF(-8, 0), ctr + QPointF(8, 0));
                    p.drawLine(ctr + QPointF(0, -8), ctr + QPointF(0, 8));
                }
            }
        }
    }

    // Compact Studio HUD pill top-left
    const QString hud = QStringLiteral("%1×%2  •  %3 FPS  •  %4 ms")
                            .arg(m_project->width)
                            .arg(m_project->height)
                            .arg(m_project->fps)
                            .arg(m_lastRenderMs, 0, 'f', 1);
    QFont hf = font();
    hf.setPixelSize(10);
    hf.setBold(true);
    p.setFont(hf);
    const int hw = p.fontMetrics().horizontalAdvance(hud) + 20;
    const QRectF pill(10, 8, hw, 20);
    p.setPen(QColor("#293241"));
    p.setBrush(QColor(17, 23, 34, 224));
    p.drawRoundedRect(pill, 4, 4);
    p.setPen(QColor("#22c55e"));
    p.setBrush(QColor("#22c55e"));
    p.drawEllipse(QPointF(pill.left() + 8, pill.center().y()), 2.5, 2.5);
    p.setPen(QColor("#CBD5E1"));
    p.drawText(pill.adjusted(15, 0, -5, 0), Qt::AlignVCenter | Qt::AlignLeft, hud);
}

void PreviewWidget::mousePressEvent(QMouseEvent *event) {
    if (!m_project || !m_compositor) return;
    if (event->button() == Qt::MiddleButton || (event->button() == Qt::LeftButton && event->modifiers().testFlag(Qt::AltModifier))) {
        m_panning = true;
        m_dragStartWidget = event->position();
        m_dragStartPan = m_pan;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (event->button() == Qt::LeftButton) {
        const QPointF cp = widgetToComp(event->position());
        const QString hit = m_compositor->hitTestLayer(*m_project, m_timeSec, cp);
        m_selectedLayerId = hit;
        emit layerSelected(hit);
        if (!hit.isEmpty()) {
            if (const Layer *l = m_project->findLayer(hit)) {
                m_draggingLayer = true;
                m_dragStartWidget = cp;
                m_dragStartLayerPos = QPointF(l->eval(PropId::PosX, m_timeSec), l->eval(PropId::PosY, m_timeSec));
                emit layerDragStarted(hit);
                setCursor(Qt::SizeAllCursor);
            }
        }
        update();
    }
}

void PreviewWidget::mouseMoveEvent(QMouseEvent *event) {
    if (!m_project) return;
    if (m_panning) {
        m_pan = m_dragStartPan + (event->position() - m_dragStartWidget);
        update();
        return;
    }
    if (m_draggingLayer && !m_selectedLayerId.isEmpty()) {
        const QPointF cp = widgetToComp(event->position());
        const QPointF delta = cp - m_dragStartWidget;
        emit layerMoved(m_selectedLayerId, m_dragStartLayerPos.x() + delta.x(), m_dragStartLayerPos.y() + delta.y(), false);
        refreshFrame();
    }
}

void PreviewWidget::mouseReleaseEvent(QMouseEvent *) {
    if (m_panning) {
        m_panning = false;
        unsetCursor();
    }
    if (m_draggingLayer) {
        m_draggingLayer = false;
        unsetCursor();
        if (m_project && !m_selectedLayerId.isEmpty()) {
            if (const Layer *l = m_project->findLayer(m_selectedLayerId)) {
                emit layerMoved(m_selectedLayerId, l->eval(PropId::PosX, m_timeSec), l->eval(PropId::PosY, m_timeSec), true);
            }
        }
    }
}

void PreviewWidget::wheelEvent(QWheelEvent *event) {
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        const double factor = (event->angleDelta().y() > 0) ? 1.12 : 0.89;
        setZoom(m_zoom * factor);
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}

} // namespace omamotion
