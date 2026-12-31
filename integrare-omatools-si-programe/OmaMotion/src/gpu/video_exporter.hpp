#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>

namespace omamotion {

enum class ExportFormat {
    Mp4H264,
    Mp4H265,
    WebmAlpha,
    MovProRes,
    Gif
};

struct ExportSettings {
    QString outputPath;
    ExportFormat format = ExportFormat::Mp4H264;
    int width = 1920;
    int height = 1080;
    int fps = 60;
    int crf = 18;
    bool useVaapi = true;
    bool includeAudio = true;
    QString audioPath;
    double audioVolume = 1.0;
    double durationSec = 10.0;
};

class VideoExporter : public QObject {
    Q_OBJECT
public:
    explicit VideoExporter(QObject *parent = nullptr);

    /**
     * Verifică disponibilitatea nodului GPU /dev/dri/renderD128 și suportul
     * h264_vaapi în ffmpeg. Thread-safe.
     */
    static bool isVaapiAvailable();

    /**
     * Construiește lista completă de argumente ffmpeg pentru oricare dintre
     * cele 5 formate (MP4 H.264/H.265 VAAPI & CPU, WebM VP9 cu canal Alpha,
     * MOV ProRes 4444 și GIF optimizat cu palettegen/paletteuse).
     */
    static QStringList buildFfmpegArgs(const ExportSettings &s, bool actuallyUseVaapi);

    /**
     * Exportă sincron cadru cu cadru în ffmpeg via rawvideo rgba pipe:0.
     * Poate rula în siguranță din QtConcurrent::run (fără afinitate de thread UI).
     * Face fallback automat de la VAAPI la CPU dacă encodarea hardware refuză pornirea.
     */
    bool exportSync(const ExportSettings &settings,
                    const std::function<QImage(double)> &renderFrame,
                    const std::function<void(int, int, const QString &)> &onProgress,
                    QString *errOut = nullptr,
                    std::atomic<bool> *cancelFlag = nullptr);
};

} // namespace omamotion
