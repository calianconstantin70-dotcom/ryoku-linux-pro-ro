#include "video_exporter.hpp"
#include "i18n.hpp"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace omamotion {

namespace {

int normalizeDim(int d, ExportFormat fmt) {
    d = std::clamp(d, 16, 7680);
    // Formatele YUV 4:2:0 necesită dimensiuni pare
    if (fmt == ExportFormat::Mp4H264 || fmt == ExportFormat::Mp4H265 || fmt == ExportFormat::WebmAlpha) {
        if ((d & 1) != 0) d -= 1;
    }
    return std::max(16, d);
}

bool writeAllToProcess(QProcess &proc, const char *data, qint64 len, std::atomic<bool> *cancelFlag) {
    qint64 writtenTotal = 0;
    while (writtenTotal < len) {
        if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) return false;
        if (proc.state() == QProcess::NotRunning) return false;
        const qint64 n = proc.write(data + writtenTotal, len - writtenTotal);
        if (n < 0) return false;
        writtenTotal += n;
        if (proc.bytesToWrite() > 4 * 1024 * 1024) {
            if (!proc.waitForBytesWritten(5000)) {
                if (proc.state() == QProcess::NotRunning) return false;
            }
        }
    }
    return true;
}

bool runSingleExportPass(const ExportSettings &s,
                         bool useVaapi,
                         const QString &ffmpegBin,
                         const std::function<QImage(double)> &renderFrame,
                         const std::function<void(int, int, const QString &)> &onProgress,
                         QString &stderrOut,
                         bool &cancelledOut,
                         std::atomic<bool> *cancelFlag) {
    stderrOut.clear();
    cancelledOut = false;

    const int w = normalizeDim(s.width, s.format);
    const int h = normalizeDim(s.height, s.format);
    const int fps = std::clamp(s.fps, 1, 120);
    const int totalFrames = std::max(1, static_cast<int>(std::llround(s.durationSec * fps)));

    QProcess proc;
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    const QStringList args = VideoExporter::buildFfmpegArgs(s, useVaapi);

    proc.start(ffmpegBin, args);
    if (!proc.waitForStarted(8000)) {
        stderrOut = omamotion::tr("Nu s-a putut porni procesul ffmpeg.",
                                  "Could not start ffmpeg process.");
        return false;
    }

    const QString encoderTag = useVaapi
        ? omamotion::tr("VAAPI GPU", "VAAPI GPU")
        : omamotion::tr("CPU", "CPU");

    const qint64 rowBytes = static_cast<qint64>(w) * 4;
    const qint64 frameBytes = rowBytes * h;

    for (int f = 0; f < totalFrames; ++f) {
        if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) {
            cancelledOut = true;
            proc.closeWriteChannel();
            proc.terminate();
            if (!proc.waitForFinished(1500)) {
                proc.kill();
                proc.waitForFinished(500);
            }
            return false;
        }

        const double t = static_cast<double>(f) / static_cast<double>(fps);
        QImage frame = renderFrame(t);
        if (frame.isNull()) {
            frame = QImage(w, h, QImage::Format_RGBA8888);
            frame.fill(Qt::transparent);
        } else {
            if (frame.width() != w || frame.height() != h) {
                frame = frame.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            }
            if (frame.format() != QImage::Format_RGBA8888) {
                frame = frame.convertToFormat(QImage::Format_RGBA8888);
            }
        }

        bool writeOk = false;
        if (frame.bytesPerLine() == rowBytes) {
            writeOk = writeAllToProcess(proc,
                                        reinterpret_cast<const char *>(frame.constBits()),
                                        frameBytes,
                                        cancelFlag);
        } else {
            writeOk = true;
            for (int y = 0; y < h; ++y) {
                if (!writeAllToProcess(proc,
                                       reinterpret_cast<const char *>(frame.constScanLine(y)),
                                       rowBytes,
                                       cancelFlag)) {
                    writeOk = false;
                    break;
                }
            }
        }

        if (!writeOk) {
            if (cancelFlag && cancelFlag->load(std::memory_order_relaxed)) {
                cancelledOut = true;
            }
            break;
        }

        if (onProgress && ((f % 2 == 0) || f + 1 == totalFrames)) {
            const QString msg = omamotion::tr("Randare (%1) · cadrul %2 / %3",
                                              "Rendering (%1) · frame %2 / %3")
                                    .arg(encoderTag)
                                    .arg(f + 1)
                                    .arg(totalFrames);
            onProgress(f + 1, totalFrames, msg);
        }
    }

    proc.closeWriteChannel();
    const bool finished = proc.waitForFinished(120000);
    if (!finished) {
        proc.kill();
        proc.waitForFinished(1000);
    }

    stderrOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();

    if (cancelledOut) {
        return false;
    }

    if (!finished || proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (stderrOut.isEmpty()) {
            stderrOut = omamotion::tr("ffmpeg s-a încheiat cu codul %1.",
                                      "ffmpeg exited with code %1.").arg(proc.exitCode());
        }
        return false;
    }

    return true;
}

} // namespace

VideoExporter::VideoExporter(QObject *parent) : QObject(parent) {}

bool VideoExporter::isVaapiAvailable() {
    static std::once_flag flag;
    static bool available = false;
    std::call_once(flag, []() {
        if (!QFileInfo::exists(QStringLiteral("/dev/dri/renderD128"))) {
            available = false;
            return;
        }
        const QString ffmpegBin = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpegBin.isEmpty()) {
            available = false;
            return;
        }
        QProcess proc;
        proc.setProcessChannelMode(QProcess::SeparateChannels);
        proc.start(ffmpegBin, {QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
        if (!proc.waitForFinished(4000)) {
            proc.kill();
            available = false;
            return;
        }
        const QByteArray out = proc.readAllStandardOutput();
        available = out.contains("h264_vaapi");
    });
    return available;
}

QStringList VideoExporter::buildFfmpegArgs(const ExportSettings &s, bool actuallyUseVaapi) {
    QStringList args;
    const int w = normalizeDim(s.width, s.format);
    const int h = normalizeDim(s.height, s.format);
    const int fps = std::clamp(s.fps, 1, 120);
    const int crf = std::clamp(s.crf, 0, 51);

    const bool vaapiActive = actuallyUseVaapi &&
                             (s.format == ExportFormat::Mp4H264 || s.format == ExportFormat::Mp4H265);
    const bool withAudio = s.includeAudio &&
                           s.format != ExportFormat::Gif &&
                           !s.audioPath.trimmed().isEmpty() &&
                           QFileInfo::exists(s.audioPath);

    args << QStringLiteral("-y")
         << QStringLiteral("-hide_banner")
         << QStringLiteral("-loglevel") << QStringLiteral("error");

    if (vaapiActive) {
        args << QStringLiteral("-vaapi_device") << QStringLiteral("/dev/dri/renderD128");
    }

    // Intrare video raw RGBA din pipe:0
    args << QStringLiteral("-f") << QStringLiteral("rawvideo")
         << QStringLiteral("-pix_fmt") << QStringLiteral("rgba")
         << QStringLiteral("-s") << QStringLiteral("%1x%2").arg(w).arg(h)
         << QStringLiteral("-r") << QString::number(fps)
         << QStringLiteral("-i") << QStringLiteral("pipe:0");

    if (withAudio) {
        args << QStringLiteral("-i") << s.audioPath;
    }

    switch (s.format) {
    case ExportFormat::Mp4H264:
        if (vaapiActive) {
            args << QStringLiteral("-vf") << QStringLiteral("format=nv12,hwupload")
                 << QStringLiteral("-c:v") << QStringLiteral("h264_vaapi")
                 << QStringLiteral("-qp") << QString::number(std::clamp(crf, 12, 40));
        } else {
            args << QStringLiteral("-c:v") << QStringLiteral("libx264")
                 << QStringLiteral("-preset") << QStringLiteral("medium")
                 << QStringLiteral("-crf") << QString::number(crf)
                 << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
        }
        args << QStringLiteral("-movflags") << QStringLiteral("+faststart");
        break;

    case ExportFormat::Mp4H265:
        if (vaapiActive) {
            args << QStringLiteral("-vf") << QStringLiteral("format=nv12,hwupload")
                 << QStringLiteral("-c:v") << QStringLiteral("hevc_vaapi")
                 << QStringLiteral("-qp") << QString::number(std::clamp(crf, 12, 40));
        } else {
            args << QStringLiteral("-c:v") << QStringLiteral("libx265")
                 << QStringLiteral("-preset") << QStringLiteral("medium")
                 << QStringLiteral("-crf") << QString::number(crf)
                 << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p")
                 << QStringLiteral("-tag:v") << QStringLiteral("hvc1");
        }
        args << QStringLiteral("-movflags") << QStringLiteral("+faststart");
        break;

    case ExportFormat::WebmAlpha:
        args << QStringLiteral("-c:v") << QStringLiteral("libvpx-vp9")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuva420p")
             << QStringLiteral("-crf") << QString::number(std::clamp(crf, 10, 50))
             << QStringLiteral("-b:v") << QStringLiteral("0")
             << QStringLiteral("-auto-alt-ref") << QStringLiteral("0")
             << QStringLiteral("-row-mt") << QStringLiteral("1");
        break;

    case ExportFormat::MovProRes:
        args << QStringLiteral("-c:v") << QStringLiteral("prores_ks")
             << QStringLiteral("-profile:v") << QStringLiteral("4")
             << QStringLiteral("-pix_fmt") << QStringLiteral("yuva444p10le")
             << QStringLiteral("-vendor") << QStringLiteral("apl0");
        break;

    case ExportFormat::Gif:
        args << QStringLiteral("-filter_complex")
             << QStringLiteral("[0:v]split[s0][s1];[s0]palettegen=stats_mode=diff[p];[s1][p]paletteuse=dither=bayer:bayer_scale=3")
             << QStringLiteral("-loop") << QStringLiteral("0");
        break;
    }

    if (withAudio) {
        args << QStringLiteral("-map") << QStringLiteral("0:v:0")
             << QStringLiteral("-map") << QStringLiteral("1:a:0");

        if (std::abs(s.audioVolume - 1.0) > 0.01) {
            const double vol = std::clamp(s.audioVolume, 0.0, 4.0);
            args << QStringLiteral("-af") << QStringLiteral("volume=%1").arg(vol, 0, 'f', 2);
        }

        if (s.format == ExportFormat::WebmAlpha) {
            args << QStringLiteral("-c:a") << QStringLiteral("libopus")
                 << QStringLiteral("-b:a") << QStringLiteral("160k");
        } else {
            args << QStringLiteral("-c:a") << QStringLiteral("aac")
                 << QStringLiteral("-b:a") << QStringLiteral("192k");
        }
        args << QStringLiteral("-shortest");
    }

    args << s.outputPath;
    return args;
}

bool VideoExporter::exportSync(const ExportSettings &settings,
                               const std::function<QImage(double)> &renderFrame,
                               const std::function<void(int, int, const QString &)> &onProgress,
                               QString *errOut,
                               std::atomic<bool> *cancelFlag) {
    if (settings.outputPath.trimmed().isEmpty()) {
        if (errOut) {
            *errOut = omamotion::tr("Calea fișierului de export este goală.",
                                    "Export output path is empty.");
        }
        return false;
    }
    if (!renderFrame) {
        if (errOut) {
            *errOut = omamotion::tr("Callback-ul de randare lipsește.",
                                    "Frame render callback is missing.");
        }
        return false;
    }
    if (settings.durationSec <= 0.0 || settings.fps <= 0) {
        if (errOut) {
            *errOut = omamotion::tr("Durata sau FPS-ul de export este invalid.",
                                    "Export duration or FPS is invalid.");
        }
        return false;
    }

    const QString ffmpegBin = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    if (ffmpegBin.isEmpty()) {
        if (errOut) {
            *errOut = omamotion::tr("Utilitarul ffmpeg nu a fost găsit în sistem.",
                                    "ffmpeg executable was not found on the system.");
        }
        return false;
    }

    const QFileInfo fi(settings.outputPath);
    if (!fi.dir().exists()) {
        QDir().mkpath(fi.dir().absolutePath());
    }

    const bool wantsVaapi = settings.useVaapi &&
                            (settings.format == ExportFormat::Mp4H264 ||
                             settings.format == ExportFormat::Mp4H265) &&
                            isVaapiAvailable();

    QString stderrText;
    bool cancelled = false;

    if (wantsVaapi) {
        if (onProgress) {
            onProgress(0, std::max(1, static_cast<int>(std::llround(settings.durationSec * settings.fps))),
                       omamotion::tr("Inițializare export accelerat GPU VAAPI…",
                                     "Initializing VAAPI GPU-accelerated export…"));
        }
        if (runSingleExportPass(settings, true, ffmpegBin, renderFrame, onProgress,
                                stderrText, cancelled, cancelFlag)) {
            return true;
        }
        if (cancelled) {
            if (errOut) {
                *errOut = omamotion::tr("Exportul a fost anulat de utilizator.",
                                        "Export cancelled by user.");
            }
            return false;
        }
        if (onProgress) {
            onProgress(0, std::max(1, static_cast<int>(std::llround(settings.durationSec * settings.fps))),
                       omamotion::tr("VAAPI indisponibil — reluare automată pe CPU…",
                                     "VAAPI unavailable — retrying automatically on CPU…"));
        }
    }

    const bool ok = runSingleExportPass(settings, false, ffmpegBin, renderFrame, onProgress,
                                        stderrText, cancelled, cancelFlag);
    if (!ok && errOut) {
        *errOut = cancelled
            ? omamotion::tr("Exportul a fost anulat de utilizator.", "Export cancelled by user.")
            : stderrText.left(300);
    }
    return ok;
}

} // namespace omamotion
