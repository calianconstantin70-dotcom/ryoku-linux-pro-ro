#pragma once

#include <QColor>
#include <QImage>

namespace omamotion {

/**
 * Eliminare automată de fundal fără green-screen.
 * Eșantionează culorile dominante din borduri, rulează flood-fill moale
 * din exterior (protejând subiectul din centru), aplică feathering alfa
 * pe contur și decontaminare subtilă a marginilor.
 */
QImage removeBackgroundAuto(const QImage &src, double tolerance = 0.22, double softness = 0.10);

/**
 * Eliminare chroma-key (green screen / blue screen / culoare arbitrară)
 * în spațiu cromatic YCbCr + distanță RGB, cu despill subtil pe margini.
 */
QImage applyChromaKey(const QImage &src, const QColor &keyColor, double tolerance, double softness);

/**
 * Blur Gaussian aproximat rapid prin 3 treceri box-blur separabile
 * orizontal/vertical pe QImage::Format_ARGB32_Premultiplied. Thread-safe.
 */
QImage fastBoxBlur(const QImage &src, int radius);

/**
 * Ajustare de culoare: luminozitate, contrast și saturație.
 * Fiecare parametru acceptă intervalul [-100, +100].
 */
QImage applyColorGrade(const QImage &src, double brightness, double contrast, double saturation);

} // namespace omamotion
