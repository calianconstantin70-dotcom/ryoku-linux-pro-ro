#pragma once

#include "model.hpp"

#include <QColor>
#include <QImage>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

namespace omamotion {

enum class AiBackend {
    FantasiLocal,
    Gemini,
    Ollama
};

struct FantasiModelInfo {
    QString id;
    QString name;
    QString kind; // "image" | "audio"
    bool installed = false;
    bool supportsEdit = false;
    bool vulkan = false;
    bool best = false;
    double downloadGib = 0.0;
};

struct FantasiMotionPlan {
    QString title;
    QString subtitle;
    double durationSec = 10.0;
    double bpm = 120.0;
    TextPreset textPreset = TextPreset::NeonGlow;
    QColor accentColor = QColor(QStringLiteral("#22c55e"));
    QColor secondaryColor = QColor(QStringLiteral("#8B5CF6"));
    QString bgPromptEn;
    bool includeRing = true;
    bool includeBar = true;
    bool includeLogoSlot = false;
    QString summaryRo;
};

class FantasiAi : public QObject {
    Q_OBJECT
public:
    explicit FantasiAi(QObject *parent = nullptr);
    ~FantasiAi() override;

    static QString translatePromptRoToEn(const QString &prompt);
    static FantasiMotionPlan parsePromptToMotionPlan(const QString &promptRoOrEn);
    static MotionProject buildProjectFromPlan(const FantasiMotionPlan &plan,
                                              int w, int h, int fps,
                                              const QImage &bgImage = QImage(),
                                              const QString &logoPath = QString());

    void discoverModels();
    void generateBackdrop(const QString &recipeId, const QString &promptRoOrEn,
                          int width, int height);
    void planFromPromptAsync(const QString &prompt, AiBackend backend,
                             const QString &endpointOrKey = QString(),
                             const QString &model = QString());
    void cancel();
    bool isBusy() const;

signals:
    void modelsDiscovered(const QList<FantasiModelInfo> &models);
    void progressMessage(const QString &msg);
    void imageReady(const QImage &image, const QString &usedPromptEn);
    void motionPlanReady(const FantasiMotionPlan &plan);
    void failed(const QString &error);

private:
    enum class State {
        Idle,
        CheckingStatus,
        CheckingRuntime,
        StartingHold,
        StartingModel,
        RefreshingPort,
        ProbingAuth,
        CheckingReady,
        SubmittingJob,
        PollingJob,
        DrainingCancel,
        StoppingModel
    };

    void abortDiscovery();
    void abortPlanRequest();
    void startNextStepAfterStatus(const QJsonObject &spec);
    void startHoldProcess();
    void startModelProcess();
    void refreshModelPort();
    void probeAuthEndpoint();
    void checkServiceReady();
    void submitImgGenJob();
    void scheduleNextPoll();
    void pollJobStatus();
    void beginCancelDrain();
    void pollCancelDrain();
    void releaseHoldAndStop(bool emitCompletion, const QImage &img = QImage(),
                            const QString &errMsg = QString());
    void finishCleanup(bool emitCompletion, const QImage &img, const QString &errMsg);
    void terminateProcessSync(QProcess *&proc);
    void terminateProcessAsync(QProcess *&proc);
    QNetworkRequest makeLoopbackRequest(const QString &path,
                                        const QString &bearerKey = QString()) const;
    static bool readLocalApiKey(QString &outKey, QString &outErr);
    static QList<FantasiModelInfo> parseModelsListOutput(const QByteArray &raw);
    static FantasiMotionPlan mergeJsonPlan(const FantasiMotionPlan &fallback,
                                           const QString &rawText);

    QNetworkAccessManager m_net;
    QNetworkAccessManager m_planNet;

    QProcess *m_discoverProc = nullptr;
    QTimer *m_discoverTimer = nullptr;
    QNetworkReply *m_planReply = nullptr;

    State m_state = State::Idle;
    quint64 m_generation = 0;
    quint64 m_planGeneration = 0;
    bool m_destroying = false;
    QString m_recipeId;
    QString m_usedPromptEn;
    int m_width = 1024;
    int m_height = 576;
    quint32 m_seed = 0;
    bool m_wasActive = false;
    bool m_startedByUs = false;
    bool m_cancelRequested = false;
    int m_port = 0;
    QString m_apiKey;
    QString m_jobId;
    QString m_lastProgressMsg;
    QString m_pendingError;
    QImage m_pendingImage;
    int m_readyRetries = 0;
    int m_cancelDrainTicks = 0;

    QProcess *m_holdProc = nullptr;
    QProcess *m_cmdProc = nullptr;
    QTimer *m_cmdTimer = nullptr;
    QTimer *m_pollTimer = nullptr;
    QNetworkReply *m_reply = nullptr;
};

} // namespace omamotion
