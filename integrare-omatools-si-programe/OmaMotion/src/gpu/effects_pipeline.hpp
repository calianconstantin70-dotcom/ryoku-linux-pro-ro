#pragma once

#include "model.hpp"

#include <QColor>
#include <QImage>
#include <cstdint>

namespace omamotion {

namespace fx {

/**
 * Blur Gaussian aproximat rapid prin 3 treceri box-blur separabile
 * orizontal/vertical pe QImage::Format_ARGB32_Premultiplied. Thread-safe.
 */
QImage fastBoxBlur(const QImage &src, int radius);

/**
 * Ajustare de culoare: luminozitate, contrast și saturație [-100, +100].
 */
QImage applyColorGrade(const QImage &src, double brightness, double contrast, double saturation);

/**
 * Eliminare chroma-key (green screen / blue screen / culoare arbitrară).
 */
QImage applyChromaKey(const QImage &src, const QColor &keyColor, double tolerance, double softness);

/**
 * Mască decupată (Rectangle / Ellipse / RoundedRect) cu feathering și inversare.
 */
void applyLayerMask(QImage &img, const MaskSettings &mask);

/**
 * 1. RGB Chromatic Aberration — decalaj pixel pe canalele R / B față de G.
 */
QImage applyChromaticAberration(const QImage &src, double offsetX, double offsetY);

/**
 * 2. Film Grain — zgomot analogic animat și determinist (hash rapid per bloc/cadru).
 */
QImage applyFilmGrain(const QImage &src, double strength, double size, uint32_t seed);

/**
 * 3. Cinematic Vignette — întunecare/colorare radială fină spre margini.
 */
QImage applyVignette(const QImage &src, double intensity, double softness, const QColor &tint);

/**
 * 4. Directional Motion Blur — estompare liniară de mișcare după unghi și distanță.
 */
QImage applyDirectionalMotionBlur(const QImage &src, double angleDeg, double distance);

/**
 * 5. Radial / Halation Glow — extracție high-light peste threshold + blur + tint aditiv.
 */
QImage applyHalationGlow(const QImage &src, double threshold, double radius,
                         double intensity, const QColor &tint);

/**
 * 6. Duotone / LUT Color Grade — rampă cromatică umbre → lumini amestecată prin mix.
 */
QImage applyDuotoneGrade(const QImage &src, const QColor &shadows,
                         const QColor &highlights, double mix);

/**
 * Aplică suita completă de efecte noi de post-procesare (pe strat sau pe frame global).
 */
QImage applyPostEffects(const QImage &src, const Layer &layer, double timeSec, double scaleFactor);

} // namespace fx

} // namespace omamotion
