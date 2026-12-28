#include "bg_remover.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <vector>

namespace omamotion {

namespace {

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
    // Distanță perceptivă BT.601 normalizată în [0, 1]
    return std::sqrt(0.299 * dr * dr + 0.587 * dg * dg + 0.114 * db * db);
}

struct RgbSample {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    int count = 0;
};

std::vector<RgbSample> sampleBorderPalette(const QImage &img) {
    const int w = img.width();
    const int h = img.height();
    std::vector<RgbSample> raw;
    raw.reserve(256);

    const int stepX = std::max(1, w / 48);
    const int stepY = std::max(1, h / 48);

    auto pushPixel = [&](int x, int y) {
        const QRgb px = img.pixel(x, y);
        if (qAlpha(px) < 40) return;
        raw.push_back({qRed(px) / 255.0, qGreen(px) / 255.0, qBlue(px) / 255.0, 1});
    };

    for (int x = 0; x < w; x += stepX) {
        pushPixel(x, 0);
        if (h > 1) pushPixel(x, h - 1);
    }
    for (int y = stepY; y < h - 1; y += stepY) {
        pushPixel(0, y);
        if (w > 1) pushPixel(w - 1, y);
    }

    if (raw.empty()) {
        return {};
    }

    // Grupare greedy în clustere cromatice dominante
    std::vector<RgbSample> clusters;
    constexpr double kClusterThreshold = 0.11;
    for (const auto &s : raw) {
        bool merged = false;
        for (auto &c : clusters) {
            if (weightedRgbDist(s.r, s.g, s.b, c.r, c.g, c.b) <= kClusterThreshold) {
                const double n = static_cast<double>(c.count + 1);
                c.r = (c.r * c.count + s.r) / n;
                c.g = (c.g * c.count + s.g) / n;
                c.b = (c.b * c.count + s.b) / n;
                c.count += 1;
                merged = true;
                break;
            }
        }
        if (!merged) {
            clusters.push_back(s);
        }
    }

    std::sort(clusters.begin(), clusters.end(), [](const RgbSample &a, const RgbSample &b) {
        return a.count > b.count;
    });

    const int totalSamples = static_cast<int>(raw.size());
    std::vector<RgbSample> palette;
    for (const auto &c : clusters) {
        if (palette.size() >= 4) break;
        if (palette.empty() || c.count >= std::max(2, totalSamples / 18)) {
            palette.push_back(c);
        }
    }
    return palette;
}

double distanceToPalette(double r, double g, double b,
                         const std::vector<RgbSample> &palette,
                         RgbSample *nearestOut = nullptr) {
    double best = 1.0;
    const RgbSample *bestSample = nullptr;
    for (const auto &p : palette) {
        const double d = weightedRgbDist(r, g, b, p.r, p.g, p.b);
        if (d < best) {
            best = d;
            bestSample = &p;
        }
    }
    if (nearestOut && bestSample) {
        *nearestOut = *bestSample;
    }
    return best;
}

void boxBlurHorizontalPremul(const uint32_t *src, uint32_t *dst, int w, int h, int radius) {
    const double inv = 1.0 / static_cast<double>(radius * 2 + 1);
    for (int y = 0; y < h; ++y) {
        const uint32_t *rowIn = src + static_cast<size_t>(y) * w;
        uint32_t *rowOut = dst + static_cast<size_t>(y) * w;

        uint32_t sumA = 0, sumR = 0, sumG = 0, sumB = 0;
        for (int kx = -radius; kx <= radius; ++kx) {
            const int sx = std::clamp(kx, 0, w - 1);
            const uint32_t px = rowIn[sx];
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

            const int removeX = std::clamp(x - radius, 0, w - 1);
            const int addX = std::clamp(x + radius + 1, 0, w - 1);
            const uint32_t pRem = rowIn[removeX];
            const uint32_t pAdd = rowIn[addX];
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
            const int sy = std::clamp(ky, 0, h - 1);
            const uint32_t px = src[static_cast<size_t>(sy) * w + x];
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

            const int removeY = std::clamp(y - radius, 0, h - 1);
            const int addY = std::clamp(y + radius + 1, 0, h - 1);
            const uint32_t pRem = src[static_cast<size_t>(removeY) * w + x];
            const uint32_t pAdd = src[static_cast<size_t>(addY) * w + x];
            sumA += ((pAdd >> 24) & 0xFFu) - ((pRem >> 24) & 0xFFu);
            sumR += ((pAdd >> 16) & 0xFFu) - ((pRem >> 16) & 0xFFu);
            sumG += ((pAdd >> 8) & 0xFFu) - ((pRem >> 8) & 0xFFu);
            sumB += (pAdd & 0xFFu) - (pRem & 0xFFu);
        }
    }
}

void blurFloatMask(std::vector<float> &mask, int w, int h, int radius) {
    if (radius <= 0 || w <= 1 || h <= 1) return;
    std::vector<float> tmp(mask.size(), 0.0f);
    const float inv = 1.0f / static_cast<float>(radius * 2 + 1);

    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        float sum = 0.0f;
        for (int kx = -radius; kx <= radius; ++kx) {
            sum += mask[row + std::clamp(kx, 0, w - 1)];
        }
        for (int x = 0; x < w; ++x) {
            tmp[row + x] = sum * inv;
            sum += mask[row + std::clamp(x + radius + 1, 0, w - 1)]
                 - mask[row + std::clamp(x - radius, 0, w - 1)];
        }
    }

    for (int x = 0; x < w; ++x) {
        float sum = 0.0f;
        for (int ky = -radius; ky <= radius; ++ky) {
            sum += tmp[static_cast<size_t>(std::clamp(ky, 0, h - 1)) * w + x];
        }
        for (int y = 0; y < h; ++y) {
            mask[static_cast<size_t>(y) * w + x] = sum * inv;
            sum += tmp[static_cast<size_t>(std::clamp(y + radius + 1, 0, h - 1)) * w + x]
                 - tmp[static_cast<size_t>(std::clamp(y - radius, 0, h - 1)) * w + x];
        }
    }
}

} // namespace

QImage removeBackgroundAuto(const QImage &src, double tolerance, double softness) {
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) return {};

    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();
    const size_t total = static_cast<size_t>(w) * h;

    const double tol = std::clamp(tolerance, 0.02, 0.85);
    const double soft = std::clamp(softness, 0.01, 0.50);
    const double upper = tol + soft;
    const double stepLimit = std::max(0.08, upper * 0.72);

    const std::vector<RgbSample> palette = sampleBorderPalette(img);
    if (palette.empty()) {
        return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    std::vector<float> alphaMask(total, 1.0f);
    std::vector<uint8_t> visited(total, 0);
    std::vector<float> distMap(total, 1.0f);

    for (int y = 0; y < h; ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const QRgb px = line[x];
            if (qAlpha(px) < 16) {
                distMap[row + x] = 0.0f;
            } else {
                distMap[row + x] = static_cast<float>(
                    distanceToPalette(qRed(px) / 255.0, qGreen(px) / 255.0, qBlue(px) / 255.0, palette));
            }
        }
    }

    std::queue<int> q;
    auto trySeed = [&](int x, int y) {
        const int idx = y * w + x;
        if (visited[idx]) return;
        if (distMap[idx] <= upper) {
            visited[idx] = 1;
            q.push(idx);
        }
    };

    for (int x = 0; x < w; ++x) {
        trySeed(x, 0);
        if (h > 1) trySeed(x, h - 1);
    }
    for (int y = 1; y < h - 1; ++y) {
        trySeed(0, y);
        if (w > 1) trySeed(w - 1, y);
    }

    const int dx[4] = {-1, 1, 0, 0};
    const int dy[4] = {0, 0, -1, 1};

    while (!q.empty()) {
        const int cur = q.front();
        q.pop();

        const int cx = cur % w;
        const int cy = cur / w;
        const QRgb curPx = img.pixel(cx, cy);
        const double cr = qRed(curPx) / 255.0;
        const double cg = qGreen(curPx) / 255.0;
        const double cb = qBlue(curPx) / 255.0;
        const double d = static_cast<double>(distMap[cur]);

        alphaMask[cur] = static_cast<float>(smoothstep(tol * 0.85, upper, d));

        for (int dir = 0; dir < 4; ++dir) {
            const int nx = cx + dx[dir];
            const int ny = cy + dy[dir];
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
            const int nidx = ny * w + nx;
            if (visited[nidx]) continue;

            const double nd = static_cast<double>(distMap[nidx]);
            if (nd > upper) continue;

            const QRgb nPx = img.pixel(nx, ny);
            if (qAlpha(nPx) < 16) {
                visited[nidx] = 1;
                q.push(nidx);
                continue;
            }
            const double nr = qRed(nPx) / 255.0;
            const double ng = qGreen(nPx) / 255.0;
            const double nb = qBlue(nPx) / 255.0;
            if (weightedRgbDist(cr, cg, cb, nr, ng, nb) <= stepLimit) {
                visited[nidx] = 1;
                q.push(nidx);
            }
        }
    }

    // Feathering ușor pe marginile dintre subiect și fundal
    std::vector<float> feathered = alphaMask;
    blurFloatMask(feathered, w, h, 1);

    // Aplicăm masca doar în apropierea zonelor eliminate, protejând interiorul opac al subiectului
    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const size_t idx = row + x;
            const QRgb px = line[x];
            const int origA = qAlpha(px);
            if (origA == 0) continue;

            bool nearEdge = visited[idx] != 0;
            if (!nearEdge) {
                if ((x > 0 && visited[idx - 1]) || (x + 1 < w && visited[idx + 1]) ||
                    (y > 0 && visited[idx - w]) || (y + 1 < h && visited[idx + w])) {
                    nearEdge = true;
                }
            }

            const float factor = nearEdge
                ? std::clamp(0.65f * alphaMask[idx] + 0.35f * feathered[idx], 0.0f, 1.0f)
                : 1.0f;

            const int newA = std::clamp(static_cast<int>(std::lround(origA * factor)), 0, 255);
            int r = qRed(px);
            int g = qGreen(px);
            int b = qBlue(px);

            // Decontaminare subtilă a haloului de fundal pe pixelii semi-transparenți
            if (newA > 0 && newA < 235) {
                RgbSample bg;
                distanceToPalette(r / 255.0, g / 255.0, b / 255.0, palette, &bg);
                const double blend = std::clamp((1.0 - factor) * 0.45, 0.0, 0.45);
                const double denom = std::max(0.25, 1.0 - blend);
                r = std::clamp(static_cast<int>(std::lround(((r / 255.0) - blend * bg.r) / denom * 255.0)), 0, 255);
                g = std::clamp(static_cast<int>(std::lround(((g / 255.0) - blend * bg.g) / denom * 255.0)), 0, 255);
                b = std::clamp(static_cast<int>(std::lround(((b / 255.0) - blend * bg.b) / denom * 255.0)), 0, 255);
            }

            line[x] = qRgba(r, g, b, newA);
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

            // Despill subtil pentru green/blue screen
            if (newA > 0) {
                const double despillWeight = std::clamp(1.0 - smoothstep(tol, tol + soft * 2.2, dist), 0.0, 1.0);
                if (greenKey) {
                    const double avgRB = 0.5 * (r + b);
                    if (g > avgRB) {
                        const double excess = g - avgRB;
                        g -= excess * (0.45 + 0.45 * despillWeight);
                    }
                } else if (blueKey) {
                    const double avgRG = 0.5 * (r + g);
                    if (b > avgRG) {
                        const double excess = b - avgRG;
                        b -= excess * (0.45 + 0.45 * despillWeight);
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

    // 3 treceri box-blur aproximând un Gaussian curat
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

            double r = qRed(px) / 255.0;
            double g = qGreen(px) / 255.0;
            double b = qBlue(px) / 255.0;

            // Brightness
            r += bShift;
            g += bShift;
            b += bShift;

            // Contrast în jurul valorii mediane 0.5
            r = (r - 0.5) * cFactor + 0.5;
            g = (g - 0.5) * cFactor + 0.5;
            b = (b - 0.5) * cFactor + 0.5;

            // Saturation (luma BT.709)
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

} // namespace omamotion
