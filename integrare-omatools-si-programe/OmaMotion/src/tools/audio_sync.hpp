#pragma once

#include "model.hpp"

#include <QString>
#include <QVector>

namespace omamotion {

struct AudioAnalysis {
    bool ok = false;
    QString error;
    double durationSec = 0.0;
    double bpm = 0.0;
    QVector<float> waveform;
    QVector<BeatMarker> beats;
};

class AudioSync {
public:
    /**
     * Decodează orice fișier audio/video suportat de ffmpeg în PCM f32le mono 16 kHz,
     * calculează forma de undă RMS normalizată, filtrează energia bass (< 200 Hz),
     * detectează onset-urile cu prag adaptiv și estimează BPM-ul.
     */
    static AudioAnalysis analyzeFile(const QString &audioPath, int waveformBins = 400);

    /**
     * Generează automat keyframe-uri curate pentru scaleX, scaleY și glow
     * sincronizate pe markerii de beat activi în intervalul stratului.
     * Returnează numărul de beat-uri aplicate.
     */
    static int applyBeatsToLayer(Layer &layer, const QVector<BeatMarker> &beats,
                                 double scalePulse = 12.0, double glowPulse = 24.0);
};

} // namespace omamotion
