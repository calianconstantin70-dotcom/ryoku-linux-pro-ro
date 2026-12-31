#include "audio_sync.hpp"
#include "i18n.hpp"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace omamotion {

namespace {

constexpr int kSampleRate = 16000;
constexpr qint64 kMaxAudioBytes = static_cast<qint64>(kSampleRate) * 4 * 1800; // max 30 min mono f32le
constexpr double kPi = 3.14159265358979323846;

struct BiquadLowPass {
    double b0 = 0.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void configure(double sampleRate, double cutoffHz, double q = 0.70710678) {
        const double w0 = 2.0 * kPi * cutoffHz / sampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;

        b0 = ((1.0 - cosW0) * 0.5) / a0;
        b1 = (1.0 - cosW0) / a0;
        b2 = ((1.0 - cosW0) * 0.5) / a0;
        a1 = (-2.0 * cosW0) / a0;
        a2 = (1.0 - alpha) / a0;
        z1 = 0.0;
        z2 = 0.0;
    }

    inline float process(float x) {
        const double in = static_cast<double>(x);
        const double out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return static_cast<float>(out);
    }
};

double estimateBpm(const QVector<BeatMarker> &beats) {
    if (beats.size() < 2) return 0.0;

    std::vector<double> bpmCandidates;
    bpmCandidates.reserve(static_cast<size_t>(beats.size()));

    for (int i = 1; i < beats.size(); ++i) {
        const double ioi = beats[i].time - beats[i - 1].time;
        if (ioi < 0.25 || ioi > 1.8) continue;

        double bpm = 60.0 / ioi;
        // Normalizare în gama muzicală comună [75, 165] BPM pentru stabilitate la octavă
        while (bpm < 75.0) bpm *= 2.0;
        while (bpm > 165.0) bpm *= 0.5;
        bpmCandidates.push_back(bpm);
    }

    if (bpmCandidates.empty()) return 0.0;

    std::sort(bpmCandidates.begin(), bpmCandidates.end());
    const size_t n = bpmCandidates.size();
    const double median = (n % 2 == 1)
        ? bpmCandidates[n / 2]
        : 0.5 * (bpmCandidates[n / 2 - 1] + bpmCandidates[n / 2]);

    // Medie rafinată pe candidații din vecinătatea medianei (±6 BPM)
    double sum = 0.0;
    int count = 0;
    for (double v : bpmCandidates) {
        if (std::abs(v - median) <= 6.0) {
            sum += v;
            ++count;
        }
    }
    const double finalBpm = (count > 0) ? (sum / count) : median;
    return std::round(finalBpm * 10.0) / 10.0;
}

} // namespace

AudioAnalysis AudioSync::analyzeFile(const QString &audioPath, int waveformBins) {
    AudioAnalysis result;

    if (audioPath.trimmed().isEmpty() || !QFileInfo::exists(audioPath)) {
        result.error = omamotion::tr("Fișierul audio nu există.", "Audio file does not exist.");
        return result;
    }

    const QString ffmpegBin = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (ffmpegBin.isEmpty()) {
        result.error = omamotion::tr("Utilitarul ffmpeg nu a fost găsit în sistem.",
                                     "ffmpeg executable was not found on the system.");
        return result;
    }

    QProcess proc;
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    const QStringList args = {
        QStringLiteral("-v"), QStringLiteral("error"),
        QStringLiteral("-nostdin"),
        QStringLiteral("-i"), audioPath,
        QStringLiteral("-vn"),
        QStringLiteral("-ac"), QStringLiteral("1"),
        QStringLiteral("-ar"), QString::number(kSampleRate),
        QStringLiteral("-f"), QStringLiteral("f32le"),
        QStringLiteral("pipe:1"),
    };

    proc.start(ffmpegBin, args);
    if (!proc.waitForStarted(5000)) {
        result.error = omamotion::tr("Nu s-a putut porni ffmpeg pentru analiza audio.",
                                     "Could not start ffmpeg for audio analysis.");
        return result;
    }

    QByteArray pcmBytes;
    QElapsedTimer timer;
    timer.start();
    bool truncated = false;

    while (proc.state() != QProcess::NotRunning || proc.bytesAvailable() > 0) {
        if (timer.elapsed() > 60000) {
            proc.kill();
            proc.waitForFinished(1000);
            result.error = omamotion::tr("Analiza audio a expirat (timeout).",
                                         "Audio analysis timed out.");
            return result;
        }
        if (proc.bytesAvailable() > 0 || proc.waitForReadyRead(200)) {
            const QByteArray chunk = proc.readAllStandardOutput();
            if (!chunk.isEmpty()) {
                if (pcmBytes.size() + chunk.size() <= kMaxAudioBytes) {
                    pcmBytes.append(chunk);
                } else {
                    truncated = true;
                    proc.kill();
                    break;
                }
            }
        }
    }

    proc.waitForFinished(2000);
    const QString stderrText = QString::fromUtf8(proc.readAllStandardError()).trimmed();

    if (!truncated && (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)) {
        result.error = stderrText.isEmpty()
            ? omamotion::tr("ffmpeg nu a putut decoda pista audio.",
                            "ffmpeg could not decode the audio track.")
            : omamotion::tr("Eroare decodare audio: %1", "Audio decode error: %1").arg(stderrText.left(200));
        return result;
    }

    const qsizetype sampleCount = pcmBytes.size() / static_cast<qsizetype>(sizeof(float));
    if (sampleCount < 256) {
        result.error = omamotion::tr("Pista audio este goală sau prea scurtă pentru analiză.",
                                     "Audio track is empty or too short for analysis.");
        return result;
    }

    std::vector<float> samples(static_cast<size_t>(sampleCount));
    std::memcpy(samples.data(), pcmBytes.constData(), static_cast<size_t>(sampleCount) * sizeof(float));

    result.durationSec = static_cast<double>(sampleCount) / static_cast<double>(kSampleRate);

    // 1. Calcul bin-uri waveform RMS normalizate
    const int bins = std::clamp(waveformBins, 16, 4000);
    result.waveform.resize(bins);
    double maxRms = 1e-6;
    for (int i = 0; i < bins; ++i) {
        const size_t start = static_cast<size_t>(
            (static_cast<double>(i) / bins) * static_cast<double>(sampleCount));
        const size_t end = std::min(static_cast<size_t>(sampleCount),
                                    static_cast<size_t>((static_cast<double>(i + 1) / bins) * static_cast<double>(sampleCount)));
        if (end <= start) {
            result.waveform[i] = 0.0f;
            continue;
        }
        double sumSq = 0.0;
        for (size_t s = start; s < end; ++s) {
            const double v = static_cast<double>(samples[s]);
            sumSq += v * v;
        }
        const double rms = std::sqrt(sumSq / static_cast<double>(end - start));
        result.waveform[i] = static_cast<float>(rms);
        if (rms > maxRms) maxRms = rms;
    }
    for (float &v : result.waveform) {
        v = static_cast<float>(std::clamp(static_cast<double>(v) / maxRms, 0.0, 1.0));
    }

    // 2. Filtru trece-jos (< 200 Hz) pentru energia kick/bass
    BiquadLowPass lp;
    lp.configure(static_cast<double>(kSampleRate), 185.0, 0.70710678);
    std::vector<float> bassSamples(samples.size());
    for (size_t i = 0; i < samples.size(); ++i) {
        bassSamples[i] = lp.process(samples[i]);
    }

    // 3. Anvelopă de energie (hop 10 ms, fereastră 20 ms)
    constexpr size_t kHop = 160;    // 10 ms @ 16 kHz
    constexpr size_t kWin = 320;    // 20 ms
    const size_t numFrames = (samples.size() > kWin) ? ((samples.size() - kWin) / kHop) : 0;

    if (numFrames >= 8) {
        std::vector<double> bassEnv(numFrames, 0.0);
        std::vector<double> fullEnv(numFrames, 0.0);
        for (size_t f = 0; f < numFrames; ++f) {
            const size_t base = f * kHop;
            double bSq = 0.0;
            double fSq = 0.0;
            for (size_t k = 0; k < kWin; ++k) {
                const double bv = static_cast<double>(bassSamples[base + k]);
                const double fv = static_cast<double>(samples[base + k]);
                bSq += bv * bv;
                fSq += fv * fv;
            }
            bassEnv[f] = std::sqrt(bSq / static_cast<double>(kWin));
            fullEnv[f] = std::sqrt(fSq / static_cast<double>(kWin));
        }

        // Funcție de onset (half-wave rectified energy flux)
        std::vector<double> onset(numFrames, 0.0);
        double globalMean = 0.0;
        double globalMax = 1e-9;
        for (size_t f = 1; f < numFrames; ++f) {
            const double bDiff = std::max(0.0, bassEnv[f] - bassEnv[f - 1]);
            const double fDiff = std::max(0.0, fullEnv[f] - fullEnv[f - 1]);
            const double val = 0.78 * bDiff + 0.22 * fDiff;
            onset[f] = val;
            globalMean += val;
            if (val > globalMax) globalMax = val;
        }
        globalMean /= static_cast<double>(numFrames);

        // Detecție vârfuri cu prag adaptiv local (±0.45 s)
        constexpr int kWinHalf = 45;
        constexpr double kMinBeatGapSec = 0.26;
        const double floorThresh = std::max(globalMean * 1.45, globalMax * 0.14);

        double maxPeakVal = 1e-9;
        struct RawPeak {
            double time = 0.0;
            double strength = 0.0;
        };
        std::vector<RawPeak> peaks;

        for (size_t f = 2; f + 2 < numFrames; ++f) {
            const double cur = onset[f];
            if (cur <= floorThresh) continue;
            if (cur < onset[f - 1] || cur < onset[f + 1]) continue;

            const size_t lo = (f > kWinHalf) ? (f - kWinHalf) : 0;
            const size_t hi = std::min(numFrames, f + kWinHalf + 1);
            double sum = 0.0;
            double sumSq = 0.0;
            const double cnt = static_cast<double>(hi - lo);
            for (size_t j = lo; j < hi; ++j) {
                sum += onset[j];
                sumSq += onset[j] * onset[j];
            }
            const double mean = sum / cnt;
            const double var = std::max(0.0, (sumSq / cnt) - mean * mean);
            const double stddev = std::sqrt(var);
            const double adaptiveThresh = std::max(floorThresh, mean + 1.25 * stddev);

            if (cur < adaptiveThresh) continue;

            const double t = static_cast<double>(f * kHop) / static_cast<double>(kSampleRate);
            if (!peaks.empty() && (t - peaks.back().time) < kMinBeatGapSec) {
                if (cur > peaks.back().strength) {
                    peaks.back().time = t;
                    peaks.back().strength = cur;
                }
            } else {
                peaks.push_back({t, cur});
            }
            if (cur > maxPeakVal) maxPeakVal = cur;
        }

        result.beats.reserve(static_cast<qsizetype>(peaks.size()));
        for (const auto &p : peaks) {
            BeatMarker m;
            m.time = std::round(p.time * 1000.0) / 1000.0;
            m.strength = std::clamp(0.35 + 0.65 * (p.strength / maxPeakVal), 0.35, 1.0);
            result.beats.push_back(m);
        }

        result.bpm = estimateBpm(result.beats);
    }

    result.ok = true;
    return result;
}

int AudioSync::applyBeatsToLayer(Layer &layer, const QVector<BeatMarker> &beats,
                                 double scalePulse, double glowPulse) {
    if (beats.isEmpty()) return 0;

    const double baseSx = layer.scaleX.baseValue;
    const double baseSy = layer.scaleY.baseValue;
    const double baseGlow = layer.glow.baseValue;

    const double tStart = layer.startTime;
    const double tEnd = layer.startTime + layer.duration;

    layer.scaleX.clear();
    layer.scaleY.clear();
    layer.glow.clear();

    layer.scaleX.setKeyframe(tStart, baseSx, EasingType::EasyEase);
    layer.scaleY.setKeyframe(tStart, baseSy, EasingType::EasyEase);
    layer.glow.setKeyframe(tStart, baseGlow, EasingType::EasyEase);

    int applied = 0;
    double lastBeatTime = -10.0;
    double lastReleaseTime = tStart;

    for (const auto &b : beats) {
        if (b.time < tStart + 0.02 || b.time > tEnd - 0.02) continue;
        if (b.time - lastBeatTime < 0.16) continue;

        const double amp = std::clamp(b.strength, 0.25, 1.25);
        const double preTime = b.time - 0.045;
        if (preTime > lastReleaseTime + 0.02) {
            layer.scaleX.setKeyframe(preTime, baseSx, EasingType::EaseIn);
            layer.scaleY.setKeyframe(preTime, baseSy, EasingType::EaseIn);
            layer.glow.setKeyframe(preTime, baseGlow, EasingType::EaseIn);
        }

        layer.scaleX.setKeyframe(b.time, baseSx + scalePulse * amp, EasingType::EaseOut);
        layer.scaleY.setKeyframe(b.time, baseSy + scalePulse * amp, EasingType::EaseOut);
        layer.glow.setKeyframe(b.time, baseGlow + glowPulse * amp, EasingType::EaseOut);

        const double postTime = std::min(tEnd, b.time + 0.16);
        if (postTime > b.time + 0.03) {
            layer.scaleX.setKeyframe(postTime, baseSx, EasingType::EasyEase);
            layer.scaleY.setKeyframe(postTime, baseSy, EasingType::EasyEase);
            layer.glow.setKeyframe(postTime, baseGlow, EasingType::EasyEase);
            lastReleaseTime = postTime;
        } else {
            lastReleaseTime = b.time;
        }

        lastBeatTime = b.time;
        ++applied;
    }

    return applied;
}

} // namespace omamotion
