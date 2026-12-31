#include "effects_pipeline.hpp"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <vector>

namespace omamotion {

namespace fx {

namespace {

constexpr double kPi = 3.14159265358979323846;

inline double smoothstep(double edge0, double edge1, double x) {
    if (edge1 <= edge0 + 1e-6) return x >= edge1 ? 1.0 : 0.0;
    const double t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

inline double weightedRgbDist(double r1, double g1, double b1,
                              double r2, double g2, double b2) {
    const double dr = r1 - r2;
    const double dg = g1 - g2;
    const double db = b1 - b2;
    return std::sqrt(0.299 * dr * dr + 0.587 * dg * dg + 0.114 * db * db);
}

inline uint32_t hashNoise(uint32_t x, uint32_t y, uint32_t seed) {
    uint32_t h = x * 374761393u + y * 668265263u + seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

void boxBlurHorizontalPremul(const uint32_t *src, uint32_t *dst, int w, int h, int radius) {
    const double inv = 1.0 / static_cast<double>(radius * 2 + 1);
    for (int y = 0; y < h; ++y) {
        const uint32_t *rowIn = src + static_cast<size_t>(y) * w;
        uint32_t *rowOut = dst + static_cast<size_t>(y) * w;

        uint32_t sumA = 0, sumR = 0, sumG = 0, sumB = 0;
        for (int kx = -radius; kx <= radius; ++kx) {
            const uint32_t px = rowIn[std::clamp(kx, 0, w - 1)];
            sumA += (px >> 24) & 0xFFu;
            sumR += (px >> 16) & 0xFFu;
            sumG += (px >> 8) & 0xFFu;
            sumB += px & 0xFFu;
        }

        for (int x = 0; x < w; ++x) {
            const uint32_t a = static_cast<uint32_t>(std::clamp(static_cast<int>(sumA * inv + 0.5), 0, 255));
            const uint32_t r = static_cast<uint32_t>(std::clamp(static_cast<int>(sumR * inv + 0.5), 0, 255));
            const uint32_t g = static_cast<uint32_t>(std::clamp(static_cast<int>(sumG * inv + 0.5), 0, 255));
            const uint32_t b = static_cast<uint32_t>(std::clamp(static_cast<int>(sumB * inv + 0.5), 0, 255));
            rowOut[x] = (a << 24) | (r << 16) | (g << 8) | b;

            const uint32_t pRem = rowIn[std::clamp(x - radius, 0, w - 1)];
            const uint32_t pAdd = rowIn[std::clamp(x + radius + 1, 0, w - 1)];
            sumA += ((pAdd >> 24) & 0xFFu) - ((pRem >> 24) & 0xFFu);
            sumR += ((pAdd >> 16) & 0xFFu) - ((pRem >> 16) & 0xFFu);
            sumG += ((pAdd >> 8) & 0xFFu) - ((pRem >> 8) & 0xFFu);
            sumB += (pAdd & 0xFFu) - (pRem & 0xFFu);
        }
    }
}

void boxBlurVerticalPremul(const uint32_t *src, uint32_t *dst, int w, int h, int radius) {
    const double inv = 1.0 / static_cast<double>(radius * 2 + 1);
    for (int x = 0; x < w; ++x) {
        uint32_t sumA = 0, sumR = 0, sumG = 0, sumB = 0;
        for (int ky = -radius; ky <= radius; ++ky) {
            const uint32_t px = src[static_cast<size_t>(std::clamp(ky, 0, h - 1)) * w + x];
            sumA += (px >> 24) & 0xFFu;
            sumR += (px >> 16) & 0xFFu;
            sumG += (px >> 8) & 0xFFu;
            sumB += px & 0xFFu;
        }

        for (int y = 0; y < h; ++y) {
            const uint32_t a = static_cast<uint32_t>(std::clamp(static_cast<int>(sumA * inv + 0.5), 0, 255));
            const uint32_t r = static_cast<uint32_t>(std::clamp(static_cast<int>(sumR * inv + 0.5), 0, 255));
            const uint32_t g = static_cast<uint32_t>(std::clamp(static_cast<int>(sumG * inv + 0.5), 0, 255));
            const uint32_t b = static_cast<uint32_t>(std::clamp(static_cast<int>(sumB * inv + 0.5), 0, 255));
            dst[static_cast<size_t>(y) * w + x] = (a << 24) | (r << 16) | (g << 8) | b;

            const uint32_t pRem = src[static_cast<size_t>(std::clamp(y - radius, 0, h - 1)) * w + x];
            const uint32_t pAdd = src[static_cast<size_t>(std::clamp(y + radius + 1, 0, h - 1)) * w + x];
            sumA += ((pAdd >> 24) & 0xFFu) - ((pRem >> 24) & 0xFFu);
            sumR += ((pAdd >> 16) & 0xFFu) - ((pRem >> 16) & 0xFFu);
            sumG += ((pAdd >> 8) & 0xFFu) - ((pRem >> 8) & 0xFFu);
            sumB += (pAdd & 0xFFu) - (pRem & 0xFFu);
        }
    }
}

} // namespace

QImage fastBoxBlur(const QImage &src, int radius) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};

    QImage img = src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (radius <= 0) return img;

    const int w = img.width();
    const int h = img.height();
    const int r = std::clamp(radius, 1, 256);

    const size_t total = static_cast<size_t>(w) * h;
    std::vector<uint32_t> bufA(total);
    std::vector<uint32_t> bufB(total);

    for (int y = 0; y < h; ++y) {
        const uint32_t *line = reinterpret_cast<const uint32_t *>(img.constScanLine(y));
        std::copy_n(line, w, bufA.data() + static_cast<size_t>(y) * w);
    }

    const int passRadius[3] = {
        std::max(1, static_cast<int>(std::lround(r * 0.65))),
        std::max(1, static_cast<int>(std::lround(r * 0.65))),
        std::max(1, static_cast<int>(std::lround(r * 0.55))),
    };

    for (int p = 0; p < 3; ++p) {
        boxBlurHorizontalPremul(bufA.data(), bufB.data(), w, h, passRadius[p]);
        boxBlurVerticalPremul(bufB.data(), bufA.data(), w, h, passRadius[p]);
    }

    for (int y = 0; y < h; ++y) {
        uint32_t *line = reinterpret_cast<uint32_t *>(img.scanLine(y));
        std::copy_n(bufA.data() + static_cast<size_t>(y) * w, w, line);
    }

    return img;
}

QImage applyColorGrade(const QImage &src, double brightness, double contrast, double saturation) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};

    if (std::abs(brightness) < 1e-4 &&
        std::abs(contrast) < 1e-4 &&
        std::abs(saturation) < 1e-4) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();

    const double bShift = std::clamp(brightness, -100.0, 100.0) / 100.0;
    const double cNorm = std::clamp(contrast, -100.0, 100.0) / 100.0;
    const double cFactor = std::pow(2.0, cNorm * 1.45);
    const double sFactor = std::clamp(1.0 + std::clamp(saturation, -100.0, 100.0) / 100.0, 0.0, 2.5);

    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const int a = qAlpha(px);
            if (a == 0) continue;

            double r = qRed(px) / 255.0 + bShift;
            double g = qGreen(px) / 255.0 + bShift;
            double b = qBlue(px) / 255.0 + bShift;

            r = (r - 0.5) * cFactor + 0.5;
            g = (g - 0.5) * cFactor + 0.5;
            b = (b - 0.5) * cFactor + 0.5;

            const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            r = luma + (r - luma) * sFactor;
            g = luma + (g - luma) * sFactor;
            b = luma + (b - luma) * sFactor;

            line[x] = qRgba(std::clamp(static_cast<int>(std::lround(r * 255.0)), 0, 255),
                            std::clamp(static_cast<int>(std::lround(g * 255.0)), 0, 255),
                            std::clamp(static_cast<int>(std::lround(b * 255.0)), 0, 255),
                            a);
        }
    }

    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage applyChromaKey(const QImage &src, const QColor &keyColor, double tolerance, double softness) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();

    const double tol = std::clamp(tolerance, 0.0, 1.0);
    const double soft = std::clamp(softness, 0.005, 1.0);

    const double kr = keyColor.redF();
    const double kg = keyColor.greenF();
    const double kb = keyColor.blueF();

    const double ky = 0.2126 * kr + 0.7152 * kg + 0.0722 * kb;
    const double kcb = (kb - ky) / 1.8556;
    const double kcr = (kr - ky) / 1.5748;

    const bool greenKey = (kg > kr + 0.08 && kg > kb + 0.08);
    const bool blueKey = (kb > kr + 0.08 && kb > kg + 0.08);

    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const int origA = qAlpha(px);
            if (origA == 0) continue;

            double r = qRed(px) / 255.0;
            double g = qGreen(px) / 255.0;
            double b = qBlue(px) / 255.0;

            const double py = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            const double pcb = (b - py) / 1.8556;
            const double pcr = (r - py) / 1.5748;

            const double dCb = pcb - kcb;
            const double dCr = pcr - kcr;
            const double chromaDist = std::sqrt(dCb * dCb + dCr * dCr);
            const double rgbDist = weightedRgbDist(r, g, b, kr, kg, kb);

            const double dist = 0.76 * chromaDist + 0.24 * rgbDist;
            const double alphaFactor = smoothstep(tol, tol + soft, dist);
            const int newA = std::clamp(static_cast<int>(std::lround(origA * alphaFactor)), 0, 255);

            if (newA > 0) {
                const double despillWeight = std::clamp(1.0 - smoothstep(tol, tol + soft * 2.2, dist), 0.0, 1.0);
                if (greenKey) {
                    const double avgRB = 0.5 * (r + b);
                    if (g > avgRB) {
                        g -= (g - avgRB) * (0.45 + 0.45 * despillWeight);
                    }
                } else if (blueKey) {
                    const double avgRG = 0.5 * (r + g);
                    if (b > avgRG) {
                        b -= (b - avgRG) * (0.45 + 0.45 * despillWeight);
                    }
                }
            }

            line[x] = qRgba(std::clamp(static_cast<int>(std::lround(r * 255.0)), 0, 255),
                            std::clamp(static_cast<int>(std::lround(g * 255.0)), 0, 255),
                            std::clamp(static_cast<int>(std::lround(b * 255.0)), 0, 255),
                            newA);
        }
    }

    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

void applyLayerMask(QImage &img, const MaskSettings &mask) {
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

// ── 1. RGB Chromatic Aberration ──────────────────────────────────────────────
QImage applyChromaticAberration(const QImage &src, double offsetX, double offsetY) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const int dx = static_cast<int>(std::lround(std::clamp(offsetX, -48.0, 48.0)));
    const int dy = static_cast<int>(std::lround(std::clamp(offsetY, -48.0, 48.0)));
    if (dx == 0 && dy == 0) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    const QImage in = src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = in.width();
    const int h = in.height();
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);

    for (int y = 0; y < h; ++y) {
        const QRgb *lineG = reinterpret_cast<const QRgb *>(in.constScanLine(y));
        const QRgb *lineR = reinterpret_cast<const QRgb *>(in.constScanLine(std::clamp(y - dy, 0, h - 1)));
        const QRgb *lineB = reinterpret_cast<const QRgb *>(in.constScanLine(std::clamp(y + dy, 0, h - 1)));
        QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));

        for (int x = 0; x < w; ++x) {
            const QRgb pxR = lineR[std::clamp(x - dx, 0, w - 1)];
            const QRgb pxG = lineG[x];
            const QRgb pxB = lineB[std::clamp(x + dx, 0, w - 1)];

            const int a = std::max({qAlpha(pxR), qAlpha(pxG), qAlpha(pxB)});
            const int r = std::min(qRed(pxR), a);
            const int g = std::min(qGreen(pxG), a);
            const int b = std::min(qBlue(pxB), a);
            dst[x] = qRgba(r, g, b, a);
        }
    }
    return out;
}

// ── 2. Film Grain (deterministic animated grain) ─────────────────────────────
QImage applyFilmGrain(const QImage &src, double strength, double size, uint32_t seed) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const double sNorm = std::clamp(strength, 0.0, 100.0) / 100.0;
    if (sNorm <= 0.002) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();
    const int cell = std::clamp(static_cast<int>(std::lround(size)), 1, 6);
    const double amp = sNorm * 68.0; // organic analog peak amplitude

    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        const uint32_t gy = static_cast<uint32_t>(y / cell);
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const int a = qAlpha(px);
            if (a == 0) continue;

            const uint32_t gx = static_cast<uint32_t>(x / cell);
            const uint32_t hVal = hashNoise(gx, gy, seed);
            // Map to [-1, +1] with slightly bell-shaped distribution
            const double n1 = (static_cast<double>(hVal & 0xFFFFu) / 32767.5) - 1.0;
            const double n2 = (static_cast<double>((hVal >> 16) & 0xFFFFu) / 32767.5) - 1.0;
            const double grain = 0.5 * (n1 + n2);

            const int r0 = qRed(px);
            const int g0 = qGreen(px);
            const int b0 = qBlue(px);
            const double luma = (0.2126 * r0 + 0.7152 * g0 + 0.0722 * b0) / 255.0;
            // Weight grain strongest in shadows/midtones like real film stock
            const double weight = 1.0 - 0.48 * luma * luma;
            const int delta = static_cast<int>(std::lround(grain * amp * weight));

            line[x] = qRgba(std::clamp(r0 + delta, 0, 255),
                            std::clamp(g0 + delta, 0, 255),
                            std::clamp(b0 + delta, 0, 255),
                            a);
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// ── 3. Cinematic Vignette ────────────────────────────────────────────────────
QImage applyVignette(const QImage &src, double intensity, double softness, const QColor &tint) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const double amt = std::clamp(intensity, 0.0, 100.0) / 100.0;
    if (amt <= 0.002) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();
    const double cx = w * 0.5;
    const double cy = h * 0.5;
    const double invRx = 1.0 / std::max(1.0, cx);
    const double invRy = 1.0 / std::max(1.0, cy);

    const double soft = std::clamp(softness, 5.0, 100.0) / 100.0;
    const double inner = std::max(0.15, 0.85 - soft * 0.58);
    const double outer = inner + std::max(0.20, soft * 0.92);

    const double tr = tint.isValid() ? tint.redF() : 0.02;
    const double tg = tint.isValid() ? tint.greenF() : 0.03;
    const double tb = tint.isValid() ? tint.blueF() : 0.04;

    for (int y = 0; y < h; ++y) {
        const double dy = (y + 0.5 - cy) * invRy;
        const double dy2 = dy * dy;
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const int a = qAlpha(px);
            if (a == 0) continue;

            const double dx = (x + 0.5 - cx) * invRx;
            const double dist = std::sqrt(dx * dx + dy2);
            const double v = smoothstep(inner, outer, dist) * amt;
            if (v <= 0.001) continue;

            const double keep = 1.0 - v;
            const int r = std::clamp(static_cast<int>(std::lround(qRed(px) * keep + tr * 255.0 * v)), 0, 255);
            const int g = std::clamp(static_cast<int>(std::lround(qGreen(px) * keep + tg * 255.0 * v)), 0, 255);
            const int b = std::clamp(static_cast<int>(std::lround(qBlue(px) * keep + tb * 255.0 * v)), 0, 255);
            line[x] = qRgba(r, g, b, a);
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

// ── 4. Directional Motion Blur ───────────────────────────────────────────────
QImage applyDirectionalMotionBlur(const QImage &src, double angleDeg, double distance) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const double dist = std::clamp(distance, 0.0, 96.0);
    if (dist < 0.75) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    const QImage in = src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = in.width();
    const int h = in.height();
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);

    const double rad = angleDeg * kPi / 180.0;
    const double dirX = std::cos(rad);
    const double dirY = std::sin(rad);

    const int halfTaps = std::clamp(static_cast<int>(std::ceil(dist * 0.5)), 1, 14);
    const int totalTaps = halfTaps * 2 + 1;
    std::vector<int> offX(totalTaps);
    std::vector<int> offY(totalTaps);
    for (int i = -halfTaps; i <= halfTaps; ++i) {
        const double frac = (static_cast<double>(i) / halfTaps) * (dist * 0.5);
        offX[i + halfTaps] = static_cast<int>(std::lround(dirX * frac));
        offY[i + halfTaps] = static_cast<int>(std::lround(dirY * frac));
    }

    const double inv = 1.0 / static_cast<double>(totalTaps);
    for (int y = 0; y < h; ++y) {
        QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            uint32_t sumA = 0, sumR = 0, sumG = 0, sumB = 0;
            for (int t = 0; t < totalTaps; ++t) {
                const int sx = std::clamp(x + offX[t], 0, w - 1);
                const int sy = std::clamp(y + offY[t], 0, h - 1);
                const QRgb px = reinterpret_cast<const QRgb *>(in.constScanLine(sy))[sx];
                sumA += qAlpha(px);
                sumR += qRed(px);
                sumG += qGreen(px);
                sumB += qBlue(px);
            }
            dst[x] = qRgba(std::clamp(static_cast<int>(sumR * inv + 0.5), 0, 255),
                           std::clamp(static_cast<int>(sumG * inv + 0.5), 0, 255),
                           std::clamp(static_cast<int>(sumB * inv + 0.5), 0, 255),
                           std::clamp(static_cast<int>(sumA * inv + 0.5), 0, 255));
        }
    }
    return out;
}

// ── 5. Radial / Halation Glow ────────────────────────────────────────────────
QImage applyHalationGlow(const QImage &src, double threshold, double radius,
                         double intensity, const QColor &tint) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const double gain = std::clamp(intensity, 0.0, 250.0) / 100.0;
    if (gain <= 0.01) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    const QImage base = src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int w = base.width();
    const int h = base.height();
    const double cutoff = std::clamp(threshold, 0.0, 0.99);
    const double tr = tint.isValid() ? tint.redF() : 1.0;
    const double tg = tint.isValid() ? tint.greenF() : 0.48;
    const double tb = tint.isValid() ? tint.blueF() : 0.27;

    // Bright-pass downsampled for fast cinematic bloom at 120 FPS
    const int dw = std::max(16, w / 2);
    const int dh = std::max(16, h / 2);
    QImage bright = base.scaled(dw, dh, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    bright = bright.convertToFormat(QImage::Format_ARGB32);

    for (int y = 0; y < dh; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(bright.scanLine(y));
        for (int x = 0; x < dw; ++x) {
            const QRgb px = line[x];
            const int a = qAlpha(px);
            if (a < 8) {
                line[x] = 0;
                continue;
            }
            const double r = qRed(px) / 255.0;
            const double g = qGreen(px) / 255.0;
            const double b = qBlue(px) / 255.0;
            const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            const double mask = smoothstep(cutoff, std::min(1.0, cutoff + 0.28), luma);
            if (mask <= 0.004) {
                line[x] = 0;
                continue;
            }
            const int br = std::clamp(static_cast<int>(std::lround((0.55 * r + 0.45 * tr) * mask * 255.0)), 0, 255);
            const int bg = std::clamp(static_cast<int>(std::lround((0.55 * g + 0.45 * tg) * mask * 255.0)), 0, 255);
            const int bb = std::clamp(static_cast<int>(std::lround((0.55 * b + 0.45 * tb) * mask * 255.0)), 0, 255);
            const int ba = std::clamp(static_cast<int>(std::lround(a * mask)), 0, 255);
            line[x] = qRgba(br, bg, bb, ba);
        }
    }

    const int blurRad = std::clamp(static_cast<int>(std::lround(radius * 0.5)), 2, 36);
    QImage bloom = fastBoxBlur(bright, blurRad).scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    QImage out = base.copy();
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    int passes = static_cast<int>(std::floor(gain));
    double rem = gain - passes;
    p.setOpacity(1.0);
    for (int i = 0; i < std::min(passes, 2); ++i) {
        p.drawImage(0, 0, bloom);
    }
    if (rem > 0.01) {
        p.setOpacity(std::clamp(rem, 0.0, 1.0));
        p.drawImage(0, 0, bloom);
    }
    return out;
}

// ── 6. Duotone / LUT Color Grade ─────────────────────────────────────────────
QImage applyDuotoneGrade(const QImage &src, const QColor &shadows,
                         const QColor &highlights, double mix) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};
    const double m = std::clamp(mix, 0.0, 100.0) / 100.0;
    if (m <= 0.002) {
        return src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();

    const double sr = shadows.isValid() ? shadows.redF() : 0.04;
    const double sg = shadows.isValid() ? shadows.greenF() : 0.09;
    const double sb = shadows.isValid() ? shadows.blueF() : 0.16;

    const double hr = highlights.isValid() ? highlights.redF() : 0.13;
    const double hg = highlights.isValid() ? highlights.greenF() : 0.77;
    const double hb = highlights.isValid() ? highlights.blueF() : 0.37;

    const double keep = 1.0 - m;

    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            const int a = qAlpha(px);
            if (a == 0) continue;

            const double r = qRed(px) / 255.0;
            const double g = qGreen(px) / 255.0;
            const double b = qBlue(px) / 255.0;
            const double luma = std::clamp(0.2126 * r + 0.7152 * g + 0.0722 * b, 0.0, 1.0);

            const double dr = sr + (hr - sr) * luma;
            const double dg = sg + (hg - sg) * luma;
            const double db = sb + (hb - sb) * luma;

            const int nr = std::clamp(static_cast<int>(std::lround((r * keep + dr * m) * 255.0)), 0, 255);
            const int ng = std::clamp(static_cast<int>(std::lround((g * keep + dg * m) * 255.0)), 0, 255);
            const int nb = std::clamp(static_cast<int>(std::lround((b * keep + db * m) * 255.0)), 0, 255);
            line[x] = qRgba(nr, ng, nb, a);
        }
    }
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage applyPostEffects(const QImage &src, const Layer &layer, double timeSec, double scaleFactor) {
    QImage img = src;
    if (img.isNull()) return img;

    if (layer.motionBlur.enabled && layer.motionBlur.distance >= 0.75) {
        img = applyDirectionalMotionBlur(img, layer.motionBlur.angle,
                                         layer.motionBlur.distance * scaleFactor);
    }
    if (layer.duotoneGrade.enabled && layer.duotoneGrade.mix > 0.2) {
        img = applyDuotoneGrade(img, layer.duotoneGrade.shadows,
                                layer.duotoneGrade.highlights, layer.duotoneGrade.mix);
    }
    if (layer.halationGlow.enabled && layer.halationGlow.intensity > 0.5) {
        img = applyHalationGlow(img, layer.halationGlow.threshold,
                                layer.halationGlow.radius * scaleFactor,
                                layer.halationGlow.intensity,
                                layer.halationGlow.tint);
    }
    if (layer.chromaticAberration.enabled &&
        (std::abs(layer.chromaticAberration.offsetX) >= 0.2 ||
         std::abs(layer.chromaticAberration.offsetY) >= 0.2)) {
        img = applyChromaticAberration(img,
                                       layer.chromaticAberration.offsetX * scaleFactor,
                                       layer.chromaticAberration.offsetY * scaleFactor);
    }
    if (layer.vignette.enabled && layer.vignette.intensity > 0.2) {
        img = applyVignette(img, layer.vignette.intensity,
                            layer.vignette.softness, layer.vignette.tint);
    }
    if (layer.filmGrain.enabled && layer.filmGrain.strength > 0.2) {
        const uint32_t seed = static_cast<uint32_t>(std::llround(timeSec * 24.0)) + 1337u;
        img = applyFilmGrain(img, layer.filmGrain.strength, layer.filmGrain.size, seed);
    }
    return img;
}

} // namespace fx

} // namespace omamotion
