#include "compositor.hpp"
#include "bg_remover.hpp"

#include <QCryptographicHash>
#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainterPath>
#include <QProcess>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace omamotion {

Compositor::Compositor() = default;
Compositor::~Compositor() = default;

void Compositor::clearCaches() {
    QMutexLocker lock(&m_cacheMutex);
    m_imageCache.clear();
    m_bgRemovedCache.clear();
    m_videoFrameCache.clear();
}

QPainter::CompositionMode Compositor::toQtBlendMode(BlendMode mode) {
    switch (mode) {
    case BlendMode::Normal:   return QPainter::CompositionMode_SourceOver;
    case BlendMode::Add:      return QPainter::CompositionMode_Plus;
    case BlendMode::Screen:   return QPainter::CompositionMode_Screen;
    case BlendMode::Multiply: return QPainter::CompositionMode_Multiply;
    case BlendMode::Overlay:  return QPainter::CompositionMode_Overlay;
    }
    return QPainter::CompositionMode_SourceOver;
}

QImage Compositor::getImageLayerBitmap(const Layer &layer) {
    if (layer.mediaPath.isEmpty()) return {};
    QImage base;
    {
        QMutexLocker lock(&m_cacheMutex);
        auto it = m_imageCache.constFind(layer.mediaPath);
        if (it != m_imageCache.constEnd()) {
            base = it.value();
        }
    }
    if (base.isNull()) {
        QImage loaded(layer.mediaPath);
        if (!loaded.isNull()) {
            base = loaded.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QMutexLocker lock(&m_cacheMutex);
            m_imageCache.insert(layer.mediaPath, base);
        }
    }
    if (base.isNull()) return {};
    if (layer.removeBackground) {
        const QString key = QStringLiteral("%1|%2").arg(layer.mediaPath).arg(layer.bgRemovalTolerance, 0, 'f', 2);
        QMutexLocker lock(&m_cacheMutex);
        auto it = m_bgRemovedCache.constFind(key);
        if (it != m_bgRemovedCache.constEnd()) return it.value();
        lock.unlock();
        QImage cut = removeBackgroundAuto(base, layer.bgRemovalTolerance, 0.10);
        lock.relock();
        m_bgRemovedCache.insert(key, cut);
        return cut;
    }
    return base;
}

QImage Compositor::getVideoFrameBitmap(const Layer &layer, double localSec, int targetW, int targetH) {
    if (layer.mediaPath.isEmpty()) return {};
    const double t = std::max(0.0, localSec + layer.mediaOffset);
    const int quantizedMs = static_cast<int>(std::llround(t * 30.0)); // cache at 30 Hz bucket
    const QString key = QStringLiteral("%1|%2|%3x%4").arg(layer.mediaPath).arg(quantizedMs).arg(targetW).arg(targetH);
    {
        QMutexLocker lock(&m_cacheMutex);
        auto it = m_videoFrameCache.constFind(key);
        if (it != m_videoFrameCache.constEnd()) return it.value();
    }

    QProcess proc;
    const QStringList args{
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-ss"), QString::number(t, 'f', 3),
        QStringLiteral("-i"), layer.mediaPath,
        QStringLiteral("-frames:v"), QStringLiteral("1"),
        QStringLiteral("-vf"), QStringLiteral("scale=%1:%2:force_original_aspect_ratio=decrease").arg(targetW).arg(targetH),
        QStringLiteral("-f"), QStringLiteral("image2pipe"),
        QStringLiteral("-vcodec"), QStringLiteral("png"),
        QStringLiteral("pipe:1"),
    };
    proc.start(QStringLiteral("ffmpeg"), args);
    QImage frame;
    if (proc.waitForFinished(4000) && proc.exitCode() == 0) {
        const QByteArray data = proc.readAllStandardOutput();
        if (!data.isEmpty()) {
            frame.loadFromData(data, "PNG");
            if (!frame.isNull()) frame = frame.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }
    }
    {
        QMutexLocker lock(&m_cacheMutex);
        if (m_videoFrameCache.size() > 96) m_videoFrameCache.clear();
        m_videoFrameCache.insert(key, frame);
    }
    return frame;
}

QImage Compositor::renderShapeLayer(const Layer &layer) {
    const int pad = static_cast<int>(std::ceil(std::max(layer.strokeWidth, 4.0) * 2.0 + 16.0));
    const int w = std::max(8, static_cast<int>(std::ceil(layer.shapeWidth)) + pad * 2);
    const int h = std::max(8, static_cast<int>(std::ceil(layer.shapeHeight)) + pad * 2);
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r(pad, pad, layer.shapeWidth, layer.shapeHeight);
    if (layer.hasFill && layer.shapeKind != ShapeKind::Line && layer.shapeKind != ShapeKind::Ring) {
        p.setBrush(layer.fillColor);
    } else {
        p.setBrush(Qt::NoBrush);
    }
    if (layer.strokeWidth > 0.0) {
        QPen pen(layer.strokeColor, layer.strokeWidth);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
    } else {
        p.setPen(Qt::NoPen);
    }

    switch (layer.shapeKind) {
    case ShapeKind::Rectangle:
        p.drawRect(r);
        break;
    case ShapeKind::RoundedRect:
        p.drawRoundedRect(r, layer.cornerRadius, layer.cornerRadius);
        break;
    case ShapeKind::Ellipse:
    case ShapeKind::Ring:
        p.drawEllipse(r);
        if (layer.shapeKind == ShapeKind::Ring) {
            // Dashed outer energy arc for visual studio polish
            QPen arcPen(layer.strokeColor.lighter(135), std::max(1.5, layer.strokeWidth * 0.55));
            arcPen.setCapStyle(Qt::RoundCap);
            p.setPen(arcPen);
            p.drawArc(r.adjusted(-10, -10, 10, 10), 20 * 16, 110 * 16);
            p.drawArc(r.adjusted(-10, -10, 10, 10), 200 * 16, 110 * 16);
        }
        break;
    case ShapeKind::Triangle: {
        QPainterPath tri;
        tri.moveTo(r.center().x(), r.top());
        tri.lineTo(r.right(), r.bottom());
        tri.lineTo(r.left(), r.bottom());
        tri.closeSubpath();
        p.drawPath(tri);
        break;
    }
    case ShapeKind::Line:
        p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()));
        break;
    }
    return img;
}

QImage Compositor::renderTextLayer(const Layer &layer, double timeSec) {
    const double lt = layer.localTime(timeSec);
    QString display = layer.text;

    if (layer.textPreset == TextPreset::Typewriter) {
        const double revealSec = std::min(1.6, std::max(0.4, layer.duration * 0.45));
        const double frac = std::clamp(lt / revealSec, 0.0, 1.0);
        const int chars = static_cast<int>(std::round(frac * display.size()));
        display = display.left(std::max(1, chars));
        if (frac < 0.99 && std::fmod(lt, 0.5) < 0.25) display += QStringLiteral("_");
    }

    QFont font(layer.fontFamily, std::max(10, layer.fontSize));
    font.setBold(layer.fontBold);
    font.setLetterSpacing(QFont::AbsoluteSpacing, layer.letterSpacing);

    QFontMetricsF fm(font);
    const QRectF raw = fm.boundingRect(QRectF(0, 0, 3200, 1200), Qt::AlignCenter, display.isEmpty() ? QStringLiteral(" ") : display);
    const int pad = 42;
    const int w = std::max(64, static_cast<int>(std::ceil(raw.width())) + pad * 2);
    const int h = std::max(48, static_cast<int>(std::ceil(raw.height())) + pad * 2);

    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setFont(font);

    const QRectF drawRect(pad, pad, w - pad * 2, h - pad * 2);

    if (layer.textPreset == TextPreset::Glitch) {
        const double pulse = std::sin(lt * 19.0) * std::sin(lt * 7.3);
        const bool burst = std::abs(pulse) > 0.62;
        const double dx = burst ? (pulse > 0 ? 7.0 : -7.0) : 1.5;
        p.setPen(QColor(255, 45, 110, burst ? 200 : 85));
        p.drawText(drawRect.translated(-dx, 0), Qt::AlignCenter, display);
        p.setPen(QColor(34, 211, 238, burst ? 200 : 85));
        p.drawText(drawRect.translated(dx, 0), Qt::AlignCenter, display);
    }

    p.setPen(layer.textColor);
    p.drawText(drawRect, Qt::AlignCenter, display);
    return img;
}

void Compositor::applyLayerMask(QImage &img, const MaskSettings &mask) const {
    if (mask.shape == MaskShape::None || img.isNull()) return;
    QImage maskImg(img.size(), QImage::Format_ARGB32_Premultiplied);
    maskImg.fill(mask.inverted ? Qt::white : Qt::transparent);

    QPainter mp(&maskImg);
    mp.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r(mask.x * img.width(), mask.y * img.height(),
                   mask.w * img.width(), mask.h * img.height());
    QPainterPath path;
    switch (mask.shape) {
    case MaskShape::Rectangle:
        path.addRect(r);
        break;
    case MaskShape::Ellipse:
        path.addEllipse(r);
        break;
    case MaskShape::RoundedRect:
        path.addRoundedRect(r, std::min(r.width(), r.height()) * 0.12,
                            std::min(r.width(), r.height()) * 0.12);
        break;
    case MaskShape::None:
        return;
    }
    if (mask.inverted) {
        mp.setCompositionMode(QPainter::CompositionMode_Clear);
        mp.fillPath(path, Qt::transparent);
    } else {
        mp.fillPath(path, Qt::white);
    }
    mp.end();

    if (mask.feather > 0.5) {
        maskImg = fastBoxBlur(maskImg, static_cast<int>(std::clamp(mask.feather, 1.0, 40.0)));
    }

    QPainter p(&img);
    p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    p.drawImage(0, 0, maskImg);
}

QImage Compositor::renderLayerContent(const Layer &layer, double timeSec, double scaleFactor, bool *outHasBounds) {
    QImage content;
    switch (layer.type) {
    case LayerType::Text:
        content = renderTextLayer(layer, timeSec);
        break;
    case LayerType::Shape:
        content = renderShapeLayer(layer);
        break;
    case LayerType::Image:
        content = getImageLayerBitmap(layer);
        break;
    case LayerType::Video: {
        const int tw = std::max(64, static_cast<int>(1920 * scaleFactor));
        const int th = std::max(64, static_cast<int>(1080 * scaleFactor));
        content = getVideoFrameBitmap(layer, layer.localTime(timeSec), tw, th);
        if (content.isNull()) {
            // Placeholder curat dacă fișierul lipsește încă
            content = QImage(640, 360, QImage::Format_ARGB32_Premultiplied);
            content.fill(QColor(23, 30, 42, 220));
            QPainter pp(&content);
            pp.setPen(QPen(QColor("#3B82F6"), 3));
            pp.drawRect(3, 3, 634, 354);
            pp.setPen(QColor("#CBD5E1"));
            pp.drawText(content.rect(), Qt::AlignCenter, layer.name + QStringLiteral("\n[Video]"));
        } else if (layer.removeBackground) {
            content = removeBackgroundAuto(content, layer.bgRemovalTolerance, 0.10);
        }
        break;
    }
    case LayerType::Effect:
    case LayerType::Audio:
        if (outHasBounds) *outHasBounds = false;
        return {};
    }

    if (outHasBounds) *outHasBounds = !content.isNull();
    if (content.isNull()) return {};

    // Chroma Key (Green Screen)
    if (layer.chromaKey.enabled) {
        content = applyChromaKey(content, layer.chromaKey.color, layer.chromaKey.tolerance, layer.chromaKey.softness);
    }

    // Color Grading
    const double br = layer.eval(PropId::Brightness, timeSec);
    const double ct = layer.eval(PropId::Contrast, timeSec);
    const double sat = layer.eval(PropId::Saturation, timeSec);
    if (std::abs(br) > 0.5 || std::abs(ct) > 0.5 || std::abs(sat) > 0.5) {
        content = applyColorGrade(content, br, ct, sat);
    }

    // Blur (plus Blur Reveal text preset!)
    double blurRad = std::max(0.0, layer.eval(PropId::Blur, timeSec));
    if (layer.type == LayerType::Text && layer.textPreset == TextPreset::BlurReveal) {
        const double lt = layer.localTime(timeSec);
        if (lt < 1.1) {
            blurRad += (1.0 - evaluateEasing(lt / 1.1, EasingType::EaseOut)) * 22.0;
        }
    }
    if (blurRad >= 1.0) {
        content = fastBoxBlur(content, static_cast<int>(std::clamp(blurRad * scaleFactor, 1.0, 48.0)));
    }

    // Mask
    if (layer.mask.shape != MaskShape::None) {
        applyLayerMask(content, layer.mask);
    }

    // Glow / Strălucire (additive tinted blur behind content)
    double glowVal = std::max(0.0, layer.eval(PropId::Glow, timeSec));
    if (layer.type == LayerType::Text && layer.textPreset == TextPreset::NeonGlow) {
        glowVal = std::max(glowVal, 18.0 + 10.0 * std::sin(layer.localTime(timeSec) * 3.8));
    }
    if (glowVal >= 2.0 || layer.dropShadow.enabled) {
        const int extraPad = static_cast<int>(std::ceil(std::max(glowVal, layer.dropShadow.enabled ? layer.dropShadow.blur : 0.0) * 1.6)) + 16;
        QImage fx(content.width() + extraPad * 2, content.height() + extraPad * 2, QImage::Format_ARGB32_Premultiplied);
        fx.fill(Qt::transparent);
        QPainter fp(&fx);

        if (layer.dropShadow.enabled) {
            QImage sh(content.size(), QImage::Format_ARGB32_Premultiplied);
            sh.fill(layer.dropShadow.color);
            QPainter sp(&sh);
            sp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            sp.drawImage(0, 0, content);
            sp.end();
            const int sb = std::clamp(static_cast<int>(std::round(layer.dropShadow.blur * scaleFactor)), 1, 32);
            sh = fastBoxBlur(sh, sb);
            fp.drawImage(extraPad + static_cast<int>(layer.dropShadow.offsetX),
                         extraPad + static_cast<int>(layer.dropShadow.offsetY), sh);
        }

        if (glowVal >= 2.0) {
            QColor gCol = (layer.type == LayerType::Text) ? layer.glowColor : layer.strokeColor;
            if (!gCol.isValid() || gCol.alpha() == 0) gCol = QColor(QStringLiteral("#22c55e"));
            gCol.setAlpha(210);
            QImage gl(content.size(), QImage::Format_ARGB32_Premultiplied);
            gl.fill(gCol);
            QPainter gp(&gl);
            gp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            gp.drawImage(0, 0, content);
            gp.end();
            const int gr = std::clamp(static_cast<int>(std::round(glowVal * 0.55)), 2, 28);
            gl = fastBoxBlur(gl, gr);
            fp.setCompositionMode(QPainter::CompositionMode_Plus);
            fp.drawImage(extraPad, extraPad, gl);
            fp.drawImage(extraPad, extraPad, gl);
            fp.setCompositionMode(QPainter::CompositionMode_SourceOver);
        }

        fp.drawImage(extraPad, extraPad, content);
        return fx;
    }

    return content;
}

QRectF Compositor::layerLocalBounds(const Layer &layer) const {
    if (layer.type == LayerType::Shape) {
        return QRectF(-layer.shapeWidth * 0.5, -layer.shapeHeight * 0.5, layer.shapeWidth, layer.shapeHeight);
    }
    if (layer.type == LayerType::Text) {
        QFont font(layer.fontFamily, std::max(10, layer.fontSize));
        font.setBold(layer.fontBold);
        font.setLetterSpacing(QFont::AbsoluteSpacing, layer.letterSpacing);
        QFontMetricsF fm(font);
        const QRectF raw = fm.boundingRect(layer.text.isEmpty() ? QStringLiteral("OMA") : layer.text);
        const double w = std::max(120.0, raw.width() + 40.0);
        const double h = std::max(56.0, raw.height() + 28.0);
        return QRectF(-w * 0.5, -h * 0.5, w, h);
    }
    if (layer.type == LayerType::Image) {
        auto it = m_imageCache.constFind(layer.mediaPath);
        if (it != m_imageCache.constEnd() && !it.value().isNull()) {
            return QRectF(-it.value().width() * 0.5, -it.value().height() * 0.5,
                          it.value().width(), it.value().height());
        }
        return QRectF(-260, -160, 520, 320);
    }
    if (layer.type == LayerType::Video) {
        return QRectF(-320, -180, 640, 360);
    }
    return QRectF();
}

QTransform Compositor::layerTransform(const Layer &layer, double timeSec) const {
    double px = layer.eval(PropId::PosX, timeSec);
    double py = layer.eval(PropId::PosY, timeSec);
    double sx = layer.eval(PropId::ScaleX, timeSec) * 0.01;
    double sy = layer.eval(PropId::ScaleY, timeSec) * 0.01;
    double rot = layer.eval(PropId::Rotation, timeSec);

    const double lt = layer.localTime(timeSec);
    if (layer.type == LayerType::Text) {
        if (layer.textPreset == TextPreset::BeatPop && lt < 0.45) {
            const double u = lt / 0.45;
            const double bounce = 1.0 + 0.24 * std::sin(u * 3.14159265) * (1.0 - u * 0.4);
            sx *= bounce * (0.4 + 0.6 * evaluateEasing(u, EasingType::EaseOut));
            sy *= bounce * (0.4 + 0.6 * evaluateEasing(u, EasingType::EaseOut));
        } else if (layer.textPreset == TextPreset::SlideZoom && lt < 0.75) {
            const double e = evaluateEasing(lt / 0.75, EasingType::EaseOut);
            py += (1.0 - e) * 110.0;
            sx *= 0.85 + 0.15 * e;
            sy *= 0.85 + 0.15 * e;
        }
    }

    QTransform tr;
    tr.translate(px, py);
    tr.rotate(rot);
    tr.scale(sx, sy);
    return tr;
}

QString Compositor::hitTestLayer(const MotionProject &project, double timeSec, const QPointF &compPos) const {
    for (const auto &layer : project.layers) {
        if (!layer.isActiveAt(timeSec) || layer.locked) continue;
        if (layer.type == LayerType::Audio || layer.type == LayerType::Effect) continue;
        bool inv = false;
        const QTransform t = layerTransform(layer, timeSec).inverted(&inv);
        if (!inv) continue;
        const QPointF local = t.map(compPos);
        if (layerLocalBounds(layer).adjusted(-14, -14, 14, 14).contains(local)) {
            return layer.id;
        }
    }
    return {};
}

QImage Compositor::renderFrame(const MotionProject &project, double timeSec,
                               int outWidth, int outHeight, bool transparentBg) {
    const int w = (outWidth > 0) ? outWidth : project.width;
    const int h = (outHeight > 0) ? outHeight : project.height;
    const double sx = static_cast<double>(w) / std::max(1, project.width);
    const double sy = static_cast<double>(h) / std::max(1, project.height);
    const double scaleFactor = std::min(sx, sy);

    QImage frame(w, h, QImage::Format_ARGB32_Premultiplied);
    frame.fill(transparentBg ? Qt::transparent : project.backgroundColor);

    QPainter p(&frame);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Subtil grid de studio numai pe fundal opac când nu e export? Nu — păstrăm randarea curată!
    // (grid-ul de ghidare se desenează în PreviewWidget).

    bool anySolo = false;
    for (const auto &l : project.layers) {
        if (l.solo && l.visible) { anySolo = true; break; }
    }

    // Desenăm de jos în sus (index mare = fundal, index 0 = prim-plan)
    for (int i = project.layers.size() - 1; i >= 0; --i) {
        const auto &layer = project.layers[i];
        if (!layer.isActiveAt(timeSec)) continue;
        if (anySolo && !layer.solo) continue;

        if (layer.type == LayerType::Effect) {
            // Strat de ajustare globală (contrast / saturație / brightness / blur / glow)
            const double br = layer.eval(PropId::Brightness, timeSec);
            const double ct = layer.eval(PropId::Contrast, timeSec);
            const double sat = layer.eval(PropId::Saturation, timeSec);
            const double bl = layer.eval(PropId::Blur, timeSec);
            p.end();
            if (std::abs(br) > 0.5 || std::abs(ct) > 0.5 || std::abs(sat) > 0.5) {
                frame = applyColorGrade(frame, br, ct, sat);
            }
            if (bl >= 1.0) {
                frame = fastBoxBlur(frame, static_cast<int>(std::clamp(bl * scaleFactor, 1.0, 24.0)));
            }
            p.begin(&frame);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            continue;
        }
        if (layer.type == LayerType::Audio) continue;

        double opacity = std::clamp(layer.eval(PropId::Opacity, timeSec) * 0.01, 0.0, 1.0);
        if (opacity <= 0.002) continue;

        bool hasBounds = false;
        QImage content = renderLayerContent(layer, timeSec, scaleFactor, &hasBounds);
        if (!hasBounds || content.isNull()) continue;

        p.save();
        p.setOpacity(opacity);
        p.setCompositionMode(toQtBlendMode(layer.blendMode));

        QTransform tr = layerTransform(layer, timeSec) * QTransform::fromScale(sx, sy);
        p.setTransform(tr);
        const double ax = (layer.anchorX - 0.5) * content.width();
        const double ay = (layer.anchorY - 0.5) * content.height();
        p.drawImage(QPointF(-content.width() * 0.5 - ax, -content.height() * 0.5 - ay), content);
        p.restore();
    }

    return frame;
}

} // namespace omamotion
