#include "fantasi_ai.hpp"
#include "i18n.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkProxy>
#include <QNetworkRequest>
#include <QPair>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace omamotion {

namespace {

constexpr qint64 kMaxJsonPayloadBytes = 24 * 1024 * 1024;
constexpr const char *kOmarchyCli = "/usr/bin/omarchy";
constexpr const char *kPodmanCli = "/usr/bin/podman";

constexpr const char *kKnownFantasiIds[] = {
    "z-image-turbo-sdcpp",
    "flux2-klein-4b-sdcpp",
    "ace-step-1.5-turbo-acestep",
};

bool isValidRecipeId(const QString &id) {
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9._-]{0,120}$"));
    return re.match(id).hasMatch();
}

bool isValidSdcppRuntime(const QString &runtime) {
    static const QRegularExpression re(QStringLiteral("^sdcpp(?:-[a-z0-9-]+)?$"));
    return re.match(runtime).hasMatch();
}

bool isValidContainerImage(const QString &image) {
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9./:_-]{0,240}@sha256:[0-9a-f]{64}$"));
    return re.match(image).hasMatch();
}

bool isValidJobId(const QString &jobId) {
    static const QRegularExpression re(QStringLiteral("^job_[a-zA-Z0-9_-]{1,96}$"));
    return re.match(jobId).hasMatch();
}

QString stripDiacritics(QString text) {
    static const QPair<QChar, QChar> replacements[] = {
        {QChar(0x0103), QLatin1Char('a')}, {QChar(0x0102), QLatin1Char('A')},
        {QChar(0x00E2), QLatin1Char('a')}, {QChar(0x00C2), QLatin1Char('A')},
        {QChar(0x00EE), QLatin1Char('i')}, {QChar(0x00CE), QLatin1Char('I')},
        {QChar(0x0219), QLatin1Char('s')}, {QChar(0x0218), QLatin1Char('S')},
        {QChar(0x015F), QLatin1Char('s')}, {QChar(0x015E), QLatin1Char('S')},
        {QChar(0x021B), QLatin1Char('t')}, {QChar(0x021A), QLatin1Char('T')},
        {QChar(0x0163), QLatin1Char('t')}, {QChar(0x0162), QLatin1Char('T')},
    };
    for (const auto &pair : replacements) {
        text.replace(pair.first, pair.second);
    }
    return text;
}

bool containsRomanianDiacritics(const QString &text) {
    static const QString diacritics = QStringLiteral("ăâîșțşţĂÂÎȘȚŞŢ");
    for (QChar ch : text) {
        if (diacritics.contains(ch)) return true;
    }
    return false;
}

const QHash<QString, QString> &roEnDict() {
    static const QHash<QString, QString> dict = {
        // Conectori & prepoziții
        {QStringLiteral("si"), QStringLiteral("and")},
        {QStringLiteral("cu"), QStringLiteral("with")},
        {QStringLiteral("pentru"), QStringLiteral("for")},
        {QStringLiteral("pe"), QStringLiteral("on")},
        {QStringLiteral("in"), QStringLiteral("in")},
        {QStringLiteral("din"), QStringLiteral("from")},
        {QStringLiteral("de"), QStringLiteral("of")},
        {QStringLiteral("la"), QStringLiteral("at")},
        {QStringLiteral("fara"), QStringLiteral("without")},
        {QStringLiteral("sub"), QStringLiteral("under")},
        {QStringLiteral("peste"), QStringLiteral("over")},
        {QStringLiteral("sau"), QStringLiteral("or")},
        {QStringLiteral("o"), QStringLiteral("a")},
        {QStringLiteral("un"), QStringLiteral("a")},
        // Video / Motion / Design
        {QStringLiteral("video"), QStringLiteral("video")},
        {QStringLiteral("animatie"), QStringLiteral("motion animation")},
        {QStringLiteral("intro"), QStringLiteral("intro")},
        {QStringLiteral("outro"), QStringLiteral("outro")},
        {QStringLiteral("trailer"), QStringLiteral("cinematic trailer")},
        {QStringLiteral("reclama"), QStringLiteral("commercial")},
        {QStringLiteral("fundal"), QStringLiteral("background")},
        {QStringLiteral("textura"), QStringLiteral("texture")},
        {QStringLiteral("particule"), QStringLiteral("particles")},
        {QStringLiteral("scantei"), QStringLiteral("sparks")},
        {QStringLiteral("ceata"), QStringLiteral("mist")},
        {QStringLiteral("fum"), QStringLiteral("smoke")},
        {QStringLiteral("valuri"), QStringLiteral("waves")},
        {QStringLiteral("unde"), QStringLiteral("waves")},
        {QStringLiteral("forme"), QStringLiteral("shapes")},
        {QStringLiteral("geometrice"), QStringLiteral("geometric")},
        {QStringLiteral("abstract"), QStringLiteral("abstract")},
        {QStringLiteral("abstracta"), QStringLiteral("abstract")},
        {QStringLiteral("futurist"), QStringLiteral("futuristic")},
        {QStringLiteral("futurista"), QStringLiteral("futuristic")},
        {QStringLiteral("modern"), QStringLiteral("modern")},
        {QStringLiteral("moderna"), QStringLiteral("modern")},
        {QStringLiteral("minimalist"), QStringLiteral("minimalist")},
        {QStringLiteral("minimalista"), QStringLiteral("minimalist")},
        {QStringLiteral("elegant"), QStringLiteral("elegant")},
        {QStringLiteral("eleganta"), QStringLiteral("elegant")},
        {QStringLiteral("cinematic"), QStringLiteral("cinematic")},
        {QStringLiteral("epic"), QStringLiteral("epic")},
        {QStringLiteral("dinamic"), QStringLiteral("dynamic")},
        {QStringLiteral("energetic"), QStringLiteral("energetic")},
        {QStringLiteral("tehnologie"), QStringLiteral("technology")},
        {QStringLiteral("cyberpunk"), QStringLiteral("cyberpunk")},
        {QStringLiteral("digital"), QStringLiteral("digital")},
        {QStringLiteral("studio"), QStringLiteral("studio")},
        {QStringLiteral("oras"), QStringLiteral("city")},
        {QStringLiteral("spatiu"), QStringLiteral("outer space")},
        {QStringLiteral("galaxie"), QStringLiteral("galaxy")},
        {QStringLiteral("stele"), QStringLiteral("stars")},
        {QStringLiteral("noapte"), QStringLiteral("night")},
        {QStringLiteral("natura"), QStringLiteral("nature")},
        {QStringLiteral("munte"), QStringLiteral("mountain")},
        {QStringLiteral("munti"), QStringLiteral("mountains")},
        {QStringLiteral("mare"), QStringLiteral("ocean")},
        {QStringLiteral("padure"), QStringLiteral("forest")},
        {QStringLiteral("apa"), QStringLiteral("water")},
        {QStringLiteral("foc"), QStringLiteral("fire")},
        {QStringLiteral("flacari"), QStringLiteral("flames")},
        {QStringLiteral("fulger"), QStringLiteral("lightning")},
        {QStringLiteral("aurora"), QStringLiteral("aurora")},
        {QStringLiteral("sticla"), QStringLiteral("glass")},
        {QStringLiteral("metalic"), QStringLiteral("metallic")},
        {QStringLiteral("oglinda"), QStringLiteral("mirror reflection")},
        // Culori & iluminare
        {QStringLiteral("lumina"), QStringLiteral("light")},
        {QStringLiteral("lumini"), QStringLiteral("lights")},
        {QStringLiteral("stralucire"), QStringLiteral("glow")},
        {QStringLiteral("neon"), QStringLiteral("neon")},
        {QStringLiteral("umbra"), QStringLiteral("shadow")},
        {QStringLiteral("umbre"), QStringLiteral("shadows")},
        {QStringLiteral("albastru"), QStringLiteral("blue")},
        {QStringLiteral("albastra"), QStringLiteral("blue")},
        {QStringLiteral("turcoaz"), QStringLiteral("cyan")},
        {QStringLiteral("rosu"), QStringLiteral("red")},
        {QStringLiteral("rosie"), QStringLiteral("red")},
        {QStringLiteral("verde"), QStringLiteral("emerald green")},
        {QStringLiteral("smarald"), QStringLiteral("emerald")},
        {QStringLiteral("galben"), QStringLiteral("yellow")},
        {QStringLiteral("auriu"), QStringLiteral("golden")},
        {QStringLiteral("aurie"), QStringLiteral("golden")},
        {QStringLiteral("argintiu"), QStringLiteral("silver")},
        {QStringLiteral("mov"), QStringLiteral("purple")},
        {QStringLiteral("violet"), QStringLiteral("violet")},
        {QStringLiteral("roz"), QStringLiteral("pink")},
        {QStringLiteral("portocaliu"), QStringLiteral("orange")},
        {QStringLiteral("negru"), QStringLiteral("black")},
        {QStringLiteral("neagra"), QStringLiteral("black")},
        {QStringLiteral("alb"), QStringLiteral("white")},
        {QStringLiteral("alba"), QStringLiteral("white")},
        {QStringLiteral("gri"), QStringLiteral("gray")},
        {QStringLiteral("intunecat"), QStringLiteral("dark")},
        {QStringLiteral("intunecata"), QStringLiteral("dark")},
        {QStringLiteral("luminos"), QStringLiteral("bright")},
        {QStringLiteral("cald"), QStringLiteral("warm")},
        {QStringLiteral("rece"), QStringLiteral("cool")},
        // Acțiuni
        {QStringLiteral("creeaza"), QStringLiteral("create")},
        {QStringLiteral("genereaza"), QStringLiteral("generate")},
        {QStringLiteral("fa"), QStringLiteral("make")},
    };
    return dict;
}

bool looksRomanian(const QString &text) {
    if (containsRomanianDiacritics(text)) return true;
    const QString lowered = stripDiacritics(text.toLower());
    const QStringList words = lowered.split(QRegularExpression(QStringLiteral("[^a-z0-9]+")), Qt::SkipEmptyParts);
    if (words.isEmpty()) return false;

    const auto &dict = roEnDict();
    int roScore = 0;
    int enScore = 0;
    static const QSet<QString> enMarkers = {
        QStringLiteral("the"), QStringLiteral("with"), QStringLiteral("without"),
        QStringLiteral("and"), QStringLiteral("for"), QStringLiteral("from"),
        QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("background"),
        QStringLiteral("blue"), QStringLiteral("green"), QStringLiteral("red"),
        QStringLiteral("purple"), QStringLiteral("glow"), QStringLiteral("scene"),
    };
    for (const QString &w : words) {
        if (dict.contains(w)) roScore += 2;
        if (enMarkers.contains(w)) enScore += 2;
    }
    return roScore > 0 && roScore >= enScore;
}

QColor detectColor(const QString &norm, int startSkip, QColor fallback, int *matchedEnd = nullptr) {
    struct Entry {
        const char *needle;
        const char *hex;
    };
    static const Entry entries[] = {
        {"emerald", "#10B981"}, {"smarald", "#10B981"}, {"verde", "#22C55E"}, {"green", "#22C55E"},
        {"turcoaz", "#06B6D4"}, {"cyan", "#06B6D4"}, {"teal", "#14B8A6"},
        {"albastr", "#3B82F6"}, {"blue", "#3B82F6"},
        {"violet", "#8B5CF6"}, {"purple", "#8B5CF6"}, {"mov", "#A855F7"},
        {"magenta", "#EC4899"}, {"roz", "#EC4899"}, {"pink", "#EC4899"},
        {"rosu", "#EF4444"}, {"rosie", "#EF4444"}, {"red", "#EF4444"},
        {"portocali", "#F97316"}, {"orange", "#F97316"},
        {"auri", "#F59E0B"}, {"gold", "#F59E0B"}, {"galben", "#EAB308"}, {"yellow", "#EAB308"},
        {"arginti", "#CBD5E1"}, {"silver", "#CBD5E1"},
        {"alb ", "#E7EDF7"}, {"white", "#E7EDF7"},
    };
    for (const auto &e : entries) {
        const int idx = norm.indexOf(QString::fromLatin1(e.needle), startSkip);
        if (idx >= 0) {
            if (matchedEnd) *matchedEnd = idx + static_cast<int>(std::strlen(e.needle));
            return QColor(QString::fromLatin1(e.hex));
        }
    }
    if (matchedEnd) *matchedEnd = -1;
    return fallback;
}

QString stripCodeFences(QString text) {
    text = text.trimmed();
    if (text.startsWith(QStringLiteral("```"))) {
        const int nl = text.indexOf(QLatin1Char('\n'));
        if (nl >= 0) text = text.mid(nl + 1);
        const int endFence = text.lastIndexOf(QStringLiteral("```"));
        if (endFence >= 0) text = text.left(endFence);
    }
    return text.trimmed();
}

} // namespace

FantasiAi::FantasiAi(QObject *parent) : QObject(parent) {
    m_net.setProxy(QNetworkProxy::NoProxy);

    m_discoverTimer = new QTimer(this);
    m_discoverTimer->setSingleShot(true);
    connect(m_discoverTimer, &QTimer::timeout, this, [this]() {
        if (m_discoverProc && m_discoverProc->state() != QProcess::NotRunning) {
            terminateProcessSync(m_discoverProc);
            emit modelsDiscovered({});
        }
    });

    m_cmdTimer = new QTimer(this);
    m_cmdTimer->setSingleShot(true);
    connect(m_cmdTimer, &QTimer::timeout, this, [this]() {
        if (m_cmdProc && m_cmdProc->state() != QProcess::NotRunning) {
            terminateProcessSync(m_cmdProc);
        }
        if (m_state == State::StoppingModel) {
            finishCleanup(true, m_pendingImage, m_pendingError);
        } else if (m_state != State::Idle) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Comanda pentru modelul local Fantasi a expirat.",
                                             "Local Fantasi model command timed out."));
        }
    });

    m_pollTimer = new QTimer(this);
    m_pollTimer->setSingleShot(true);
    connect(m_pollTimer, &QTimer::timeout, this, [this]() {
        if (m_state == State::CheckingReady) {
            checkServiceReady();
        } else if (m_state == State::PollingJob) {
            pollJobStatus();
        } else if (m_state == State::DrainingCancel) {
            pollCancelDrain();
        }
    });
}

FantasiAi::~FantasiAi() {
    m_destroying = true;
    ++m_generation;
    ++m_planGeneration;

    if (m_discoverTimer) m_discoverTimer->stop();
    if (m_cmdTimer) m_cmdTimer->stop();
    if (m_pollTimer) m_pollTimer->stop();

    abortPlanRequest();

    if (m_reply) {
        QNetworkReply *r = m_reply;
        m_reply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }

    terminateProcessSync(m_discoverProc);
    terminateProcessSync(m_cmdProc);

    if (!m_jobId.isEmpty() && m_port >= 1024 && m_port <= 65535 && !m_apiKey.isEmpty() &&
        (m_state == State::PollingJob || m_state == State::SubmittingJob || m_state == State::DrainingCancel)) {
        QTcpSocket sock;
        sock.setProxy(QNetworkProxy::NoProxy);
        sock.connectToHost(QStringLiteral("127.0.0.1"), static_cast<quint16>(m_port));
        if (sock.waitForConnected(250)) {
            const QByteArray req =
                "POST /sdcpp/v1/jobs/" + m_jobId.toUtf8() + "/cancel HTTP/1.1\r\n"
                "Host: 127.0.0.1:" + QByteArray::number(m_port) + "\r\n"
                "Authorization: Bearer " + m_apiKey.toUtf8() + "\r\n"
                "Content-Type: application/json\r\n"
                "Content-Length: 2\r\n"
                "Connection: close\r\n\r\n{}";
            sock.write(req);
            sock.waitForBytesWritten(250);
            sock.disconnectFromHost();
        }
    }

    if (m_holdProc) {
        if (m_holdProc->state() != QProcess::NotRunning) {
            m_holdProc->closeWriteChannel();
            if (!m_holdProc->waitForFinished(800)) {
                m_holdProc->terminate();
                if (!m_holdProc->waitForFinished(500)) {
                    m_holdProc->kill();
                    m_holdProc->waitForFinished(300);
                }
            }
        }
        delete m_holdProc;
        m_holdProc = nullptr;
    }

    if ((m_startedByUs || !m_jobId.isEmpty()) && isValidRecipeId(m_recipeId)) {
        QProcess::startDetached(QString::fromLatin1(kOmarchyCli),
                                {QStringLiteral("models"), QStringLiteral("stop"),
                                 QStringLiteral("--unless-used"), m_recipeId});
    }
}

bool FantasiAi::isBusy() const {
    return m_state != State::Idle || m_planReply != nullptr;
}

void FantasiAi::terminateProcessSync(QProcess *&proc) {
    if (!proc) return;
    proc->disconnect(this);
    if (proc->state() != QProcess::NotRunning) {
        proc->closeWriteChannel();
        proc->terminate();
        if (!proc->waitForFinished(500)) {
            proc->kill();
            proc->waitForFinished(300);
        }
    }
    proc->deleteLater();
    proc = nullptr;
}

void FantasiAi::terminateProcessAsync(QProcess *&proc) {
    if (!proc) return;
    proc->disconnect(this);
    QProcess *p = proc;
    proc = nullptr;
    if (p->state() == QProcess::NotRunning) {
        p->deleteLater();
        return;
    }
    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), p, &QObject::deleteLater);
    p->closeWriteChannel();
    p->terminate();
    QTimer::singleShot(1200, p, [p]() {
        if (p->state() != QProcess::NotRunning) p->kill();
    });
}

void FantasiAi::abortDiscovery() {
    if (m_discoverTimer) m_discoverTimer->stop();
    terminateProcessSync(m_discoverProc);
}

void FantasiAi::abortPlanRequest() {
    if (m_planReply) {
        QNetworkReply *r = m_planReply;
        m_planReply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
}

QString FantasiAi::translatePromptRoToEn(const QString &prompt) {
    const QString trimmed = prompt.trimmed();
    if (trimmed.isEmpty()) return {};
    if (!looksRomanian(trimmed)) return trimmed;

    QString out = stripDiacritics(trimmed).toLower();
    static const QPair<QString, QString> phrases[] = {
        {QStringLiteral("fundal intunecat"), QStringLiteral("dark background")},
        {QStringLiteral("fundal negru"), QStringLiteral("black background")},
        {QStringLiteral("fundal futurist"), QStringLiteral("futuristic background")},
        {QStringLiteral("lumina albastra"), QStringLiteral("blue lighting")},
        {QStringLiteral("lumina verde"), QStringLiteral("emerald green lighting")},
        {QStringLiteral("lumina mov"), QStringLiteral("purple lighting")},
        {QStringLiteral("lumina neon"), QStringLiteral("neon lighting")},
        {QStringLiteral("lumina calda"), QStringLiteral("warm cinematic lighting")},
        {QStringLiteral("lumina rece"), QStringLiteral("cool cinematic lighting")},
        {QStringLiteral("particule stralucitoare"), QStringLiteral("glowing particles")},
        {QStringLiteral("stil minimalist"), QStringLiteral("minimalist style")},
        {QStringLiteral("stil cinematic"), QStringLiteral("cinematic style")},
        {QStringLiteral("aurora boreala"), QStringLiteral("aurora borealis")},
        {QStringLiteral("apus de soare"), QStringLiteral("sunset")},
        {QStringLiteral("fara text"), QStringLiteral("no text")},
        {QStringLiteral("fara logo"), QStringLiteral("no logo")},
    };
    for (const auto &p : phrases) {
        if (out.contains(p.first)) {
            out.replace(p.first, p.second);
        }
    }

    const auto &dict = roEnDict();
    const QStringList tokens = out.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    QStringList mapped;
    mapped.reserve(tokens.size());
    for (const QString &tok : tokens) {
        QString clean = tok;
        QString tail;
        while (!clean.isEmpty() && !clean.back().isLetterOrNumber()) {
            tail.prepend(clean.back());
            clean.chop(1);
        }
        if (dict.contains(clean)) {
            mapped << dict.value(clean) + tail;
        } else {
            mapped << tok;
        }
    }
    QString res = mapped.join(QLatin1Char(' ')).simplified();
    if (res.size() > 2048) res.truncate(2048);
    return res.isEmpty() ? trimmed : res;
}

FantasiMotionPlan FantasiAi::parsePromptToMotionPlan(const QString &promptRoOrEn) {
    FantasiMotionPlan plan;
    const QString raw = promptRoOrEn.trimmed();
    const QString norm = stripDiacritics(raw).toLower();

    // 1. Extragere text între ghilimele (RO/EN)
    static const QRegularExpression quoteRe(
        QStringLiteral("[\\x{201E}\\x{00AB}\"'\\x{201C}]([^\\x{201D}\\x{00BB}\"'\\x{201E}]{1,80})[\\x{201D}\\x{00BB}\"'\\x{201C}]"));
    QStringList quoted;
    auto it = quoteRe.globalMatch(raw);
    while (it.hasNext()) {
        const QString cap = it.next().captured(1).trimmed();
        if (!cap.isEmpty()) quoted.push_back(cap);
    }

    if (!quoted.isEmpty()) {
        plan.title = quoted[0].toUpper();
        if (quoted.size() >= 2) {
            plan.subtitle = quoted[1];
        }
    } else {
        static const QRegularExpression labelRe(
            QStringLiteral("(?:textul|titlul|scrie|cu text|text)\\s+[:\\-]?\\s*([^,;\\.]{2,48})"),
            QRegularExpression::CaseInsensitiveOption);
        const auto m = labelRe.match(raw);
        if (m.hasMatch()) {
            plan.title = m.captured(1).trimmed().toUpper();
        } else {
            plan.title = QStringLiteral("OMA MOTION");
        }
    }

    if (plan.subtitle.isEmpty()) {
        if (norm.contains(QStringLiteral("trailer"))) {
            plan.subtitle = omamotion::tr("PREMIERĂ STUDIO", "STUDIO PREMIERE");
        } else if (norm.contains(QStringLiteral("corporate")) || norm.contains(QStringLiteral("prezentare"))) {
            plan.subtitle = omamotion::tr("PREZENTARE OFICIALĂ", "OFFICIAL PRESENTATION");
        } else if (norm.contains(QStringLiteral("intro"))) {
            plan.subtitle = omamotion::tr("PRODUCȚIE ORIGINALĂ", "ORIGINAL PRODUCTION");
        } else {
            plan.subtitle = omamotion::tr("CREAT CU FANTASI AI", "CRAFTED WITH FANTASI AI");
        }
    }

    // 2. Durată (secunde)
    static const QRegularExpression durRe(
        QStringLiteral("(\\d+(?:[.,]\\d+)?)\\s*(?:secunde|secunda|seconds|second|sec|s)\\b"));
    const auto dm = durRe.match(norm);
    if (dm.hasMatch()) {
        QString num = dm.captured(1);
        num.replace(QLatin1Char(','), QLatin1Char('.'));
        bool ok = false;
        const double val = num.toDouble(&ok);
        if (ok) plan.durationSec = std::clamp(val, 2.0, 120.0);
    }

    // 3. BPM și energie
    static const QRegularExpression bpmRe(QStringLiteral("(\\d{2,3})\\s*bpm\\b"));
    const auto bm = bpmRe.match(norm);
    if (bm.hasMatch()) {
        plan.bpm = std::clamp(static_cast<double>(bm.captured(1).toInt()), 60.0, 200.0);
    } else if (norm.contains(QStringLiteral("trap")) || norm.contains(QStringLiteral("hip-hop")) ||
               norm.contains(QStringLiteral("hiphop")) || norm.contains(QStringLiteral("rap"))) {
        plan.bpm = 140.0;
    } else if (norm.contains(QStringLiteral("electronic")) || norm.contains(QStringLiteral("techno")) ||
               norm.contains(QStringLiteral("edm")) || norm.contains(QStringLiteral("club")) ||
               norm.contains(QStringLiteral("energetic")) || norm.contains(QStringLiteral("rapid"))) {
        plan.bpm = 128.0;
    } else if (norm.contains(QStringLiteral("cinematic")) || norm.contains(QStringLiteral("epic")) ||
               norm.contains(QStringLiteral("trailer")) || norm.contains(QStringLiteral("film"))) {
        plan.bpm = 92.0;
    } else if (norm.contains(QStringLiteral("corporate")) || norm.contains(QStringLiteral("business")) ||
               norm.contains(QStringLiteral("minimalist")) || norm.contains(QStringLiteral("elegant"))) {
        plan.bpm = 110.0;
    } else if (norm.contains(QStringLiteral("ambient")) || norm.contains(QStringLiteral("chill")) ||
               norm.contains(QStringLiteral("lofi")) || norm.contains(QStringLiteral("lo-fi"))) {
        plan.bpm = 84.0;
    } else {
        plan.bpm = 120.0;
    }

    // 4. Preset de animație text
    if (norm.contains(QStringLiteral("glitch")) || norm.contains(QStringLiteral("cyber")) ||
        norm.contains(QStringLiteral("eroare")) || norm.contains(QStringLiteral("digital"))) {
        plan.textPreset = TextPreset::Glitch;
    } else if (norm.contains(QStringLiteral("typewriter")) || norm.contains(QStringLiteral("masina de scris")) ||
               norm.contains(QStringLiteral("tastat"))) {
        plan.textPreset = TextPreset::Typewriter;
    } else if (norm.contains(QStringLiteral("beat")) || norm.contains(QStringLiteral("puls")) ||
               norm.contains(QStringLiteral("ritm")) || norm.contains(QStringLiteral("bass"))) {
        plan.textPreset = TextPreset::BeatPop;
    } else if (norm.contains(QStringLiteral("slide")) || norm.contains(QStringLiteral("zoom")) ||
               norm.contains(QStringLiteral("dinamic"))) {
        plan.textPreset = TextPreset::SlideZoom;
    } else if (norm.contains(QStringLiteral("blur")) || norm.contains(QStringLiteral("ceata")) ||
               norm.contains(QStringLiteral("cinematic")) || norm.contains(QStringLiteral("elegant"))) {
        plan.textPreset = TextPreset::BlurReveal;
    } else {
        plan.textPreset = TextPreset::NeonGlow;
    }

    // 5. Culori accent și secundar
    int end1 = -1;
    plan.accentColor = detectColor(norm, 0, QColor(QStringLiteral("#22C55E")), &end1);
    if (end1 >= 0) {
        QColor defaultSec = QColor(QStringLiteral("#8B5CF6"));
        if (plan.accentColor == defaultSec) defaultSec = QColor(QStringLiteral("#06B6D4"));
        plan.secondaryColor = detectColor(norm, end1, defaultSec);
    } else {
        plan.secondaryColor = QColor(QStringLiteral("#8B5CF6"));
    }

    // 6. Elemente compoziție
    plan.includeLogoSlot = norm.contains(QStringLiteral("logo")) ||
                           norm.contains(QStringLiteral("sigla")) ||
                           norm.contains(QStringLiteral("emblema")) ||
                           norm.contains(QStringLiteral("brand"));
    plan.includeRing = !(norm.contains(QStringLiteral("fara inel")) || norm.contains(QStringLiteral("no ring")));
    plan.includeBar = !(norm.contains(QStringLiteral("fara bara")) || norm.contains(QStringLiteral("no bar")));

    // 7. Prompt engleză curat pentru fundalul AI
    QString baseEn = translatePromptRoToEn(raw);
    if (baseEn.isEmpty()) baseEn = QStringLiteral("dark futuristic studio motion graphics backdrop");
    // Curățăm ghilimelele din promptul de fundal ca modelul să nu încerce să deseneze text
    baseEn.remove(quoteRe);
    plan.bgPromptEn = baseEn.simplified() +
                      QStringLiteral(", ultra clean dark studio motion graphics backdrop, volumetric lighting, depth of field, high contrast, no text, no watermark");

    plan.summaryRo = QStringLiteral("„%1” · %2 s · %3 BPM · %4 · %5")
                         .arg(plan.title)
                         .arg(plan.durationSec, 0, 'f', 1)
                         .arg(qRound(plan.bpm))
                         .arg(textPresetLabel(plan.textPreset))
                         .arg(plan.includeLogoSlot ? QStringLiteral("cu slot logo") : QStringLiteral("fără logo"));
    return plan;
}

MotionProject FantasiAi::buildProjectFromPlan(const FantasiMotionPlan &plan,
                                              int w, int h, int fps,
                                              const QImage &bgImage,
                                              const QString &logoPath) {
    MotionProject proj;
    proj.width = std::max(320, w);
    proj.height = std::max(240, h);
    proj.fps = std::clamp(fps, 12, 120);
    proj.duration = std::clamp(plan.durationSec, 2.0, 120.0);
    proj.bpm = std::clamp(plan.bpm, 60.0, 200.0);
    proj.name = QStringLiteral("AI · %1").arg(plan.title.left(32));
    proj.backgroundColor = QColor(QStringLiteral("#0B0E13"));

    const double cx = proj.width * 0.5;
    const double cy = proj.height * 0.5;
    const double dur = proj.duration;

    // Beat markers calculați din BPM
    const double beatStep = 60.0 / proj.bpm;
    for (double t = 0.25; t < dur - 0.1; t += beatStep) {
        const int beatIdx = static_cast<int>(proj.beatMarkers.size());
        BeatMarker bm;
        bm.time = std::round(t * 1000.0) / 1000.0;
        bm.strength = (beatIdx % 4 == 0) ? 1.0 : 0.65;
        proj.beatMarkers.push_back(bm);
    }

    // Index 0 = stratul cel mai de sus
    // 1. Slot Logo (opțional)
    if (plan.includeLogoSlot) {
        Layer logo = Layer::createDefault(LayerType::Image,
                                          omamotion::tr("Logo Brand", "Brand Logo"),
                                          proj.width, proj.height);
        logo.mediaPath = logoPath;
        logo.startTime = 0.1;
        logo.duration = dur - 0.1;
        logo.posX.baseValue = cx;
        logo.posY.baseValue = cy - proj.height * 0.22;
        logo.scaleX.setKeyframe(0.1, 70.0, EasingType::EaseOut);
        logo.scaleX.setKeyframe(0.7, 100.0, EasingType::EasyEase);
        logo.scaleY.setKeyframe(0.1, 70.0, EasingType::EaseOut);
        logo.scaleY.setKeyframe(0.7, 100.0, EasingType::EasyEase);
        logo.opacity.setKeyframe(0.1, 0.0, EasingType::EaseOut);
        logo.opacity.setKeyframe(0.55, 100.0, EasingType::EasyEase);
        logo.opacity.setKeyframe(std::max(1.0, dur - 0.5), 100.0, EasingType::EaseIn);
        logo.opacity.setKeyframe(dur, 0.0, EasingType::EaseIn);
        logo.dropShadow.enabled = true;
        logo.dropShadow.color = QColor(0, 0, 0, 175);
        logo.dropShadow.blur = 24.0;
        logo.labelColor = plan.accentColor;
        proj.layers.push_back(logo);
    }

    // 2. Titlu principal
    Layer title = Layer::createDefault(LayerType::Text,
                                       omamotion::tr("Titlu AI", "AI Title"),
                                       proj.width, proj.height);
    title.text = plan.title.isEmpty() ? QStringLiteral("OMA MOTION") : plan.title;
    title.fontFamily = QStringLiteral("Inter");
    title.fontSize = std::clamp(static_cast<int>(proj.height * 0.088), 28, 128);
    title.fontBold = true;
    title.letterSpacing = 6.0;
    title.textColor = QColor(QStringLiteral("#F1F5F9"));
    title.glowColor = plan.accentColor;
    title.textPreset = plan.textPreset;
    title.startTime = 0.25;
    title.duration = std::max(1.0, dur - 0.25);
    title.posX.baseValue = cx;
    title.posY.baseValue = plan.includeLogoSlot ? (cy + proj.height * 0.03) : (cy - proj.height * 0.03);
    title.glow.setKeyframe(0.25, 10.0, EasingType::EaseOut);
    title.glow.setKeyframe(1.0, 26.0, EasingType::EasyEase);
    title.glow.setKeyframe(std::max(1.5, dur - 0.6), 22.0, EasingType::EaseIn);
    title.opacity.setKeyframe(0.25, 0.0, EasingType::EaseOut);
    title.opacity.setKeyframe(0.75, 100.0, EasingType::EasyEase);
    title.opacity.setKeyframe(std::max(1.2, dur - 0.55), 100.0, EasingType::EaseIn);
    title.opacity.setKeyframe(dur, 0.0, EasingType::EaseIn);
    title.scaleX.setKeyframe(0.25, 90.0, EasingType::EaseOut);
    title.scaleX.setKeyframe(0.85, 100.0, EasingType::EasyEase);
    title.scaleY.setKeyframe(0.25, 90.0, EasingType::EaseOut);
    title.scaleY.setKeyframe(0.85, 100.0, EasingType::EasyEase);
    title.labelColor = plan.accentColor;
    proj.layers.push_back(title);

    // 3. Subtitlu
    if (!plan.subtitle.trimmed().isEmpty()) {
        Layer sub = Layer::createDefault(LayerType::Text,
                                         omamotion::tr("Subtitlu AI", "AI Subtitle"),
                                         proj.width, proj.height);
        sub.text = plan.subtitle.trimmed();
        sub.fontFamily = QStringLiteral("Inter");
        sub.fontSize = std::clamp(static_cast<int>(proj.height * 0.032), 16, 48);
        sub.fontBold = false;
        sub.letterSpacing = 5.0;
        sub.textColor = plan.accentColor.lighter(135);
        sub.glowColor = plan.secondaryColor;
        sub.textPreset = TextPreset::BlurReveal;
        sub.startTime = 0.6;
        sub.duration = std::max(1.0, dur - 0.6);
        sub.posX.baseValue = cx;
        sub.posY.baseValue = title.posY.baseValue + proj.height * 0.125;
        sub.opacity.setKeyframe(0.6, 0.0, EasingType::EaseOut);
        sub.opacity.setKeyframe(1.2, 92.0, EasingType::EasyEase);
        sub.opacity.setKeyframe(std::max(1.5, dur - 0.55), 92.0, EasingType::EaseIn);
        sub.opacity.setKeyframe(dur, 0.0, EasingType::EaseIn);
        sub.labelColor = plan.secondaryColor;
        proj.layers.push_back(sub);
    }

    // 4. Bară de accent animată
    if (plan.includeBar) {
        Layer bar = Layer::createDefault(LayerType::Shape,
                                         omamotion::tr("Bară Accent", "Accent Bar"),
                                         proj.width, proj.height);
        bar.shapeKind = ShapeKind::RoundedRect;
        bar.shapeWidth = proj.width * 0.34;
        bar.shapeHeight = 6.0;
        bar.cornerRadius = 3.0;
        bar.fillColor = plan.accentColor;
        bar.strokeColor = plan.secondaryColor;
        bar.strokeWidth = 0.0;
        bar.hasFill = true;
        bar.glow.baseValue = 18.0;
        bar.glowColor = plan.accentColor;
        bar.startTime = 0.45;
        bar.duration = std::max(1.0, dur - 0.45);
        bar.posX.baseValue = cx;
        bar.posY.baseValue = title.posY.baseValue + proj.height * 0.072;
        bar.scaleX.setKeyframe(0.45, 0.0, EasingType::EaseOut);
        bar.scaleX.setKeyframe(1.15, 100.0, EasingType::EasyEase);
        bar.opacity.setKeyframe(0.45, 0.0, EasingType::EaseOut);
        bar.opacity.setKeyframe(0.85, 100.0, EasingType::EasyEase);
        bar.opacity.setKeyframe(std::max(1.4, dur - 0.5), 100.0, EasingType::EaseIn);
        bar.opacity.setKeyframe(dur, 0.0, EasingType::EaseIn);
        bar.labelColor = plan.accentColor;
        proj.layers.push_back(bar);
    }

    // 5. Inel orbital rotativ
    if (plan.includeRing) {
        Layer ring = Layer::createDefault(LayerType::Shape,
                                          omamotion::tr("Inel Orbital", "Orbital Ring"),
                                          proj.width, proj.height);
        ring.shapeKind = ShapeKind::Ring;
        const double ringSize = std::min(proj.width, proj.height) * 0.62;
        ring.shapeWidth = ringSize;
        ring.shapeHeight = ringSize;
        ring.hasFill = false;
        ring.strokeColor = plan.secondaryColor;
        ring.strokeWidth = 3.5;
        ring.glow.baseValue = 20.0;
        ring.glowColor = plan.secondaryColor;
        ring.blendMode = BlendMode::Screen;
        ring.startTime = 0.0;
        ring.duration = dur;
        ring.posX.baseValue = cx;
        ring.posY.baseValue = cy;
        ring.rotation.setKeyframe(0.0, 0.0, EasingType::Linear);
        ring.rotation.setKeyframe(dur, 120.0, EasingType::Linear);
        ring.opacity.setKeyframe(0.0, 0.0, EasingType::EaseOut);
        ring.opacity.setKeyframe(0.9, 55.0, EasingType::EasyEase);
        ring.opacity.setKeyframe(std::max(1.4, dur - 0.6), 55.0, EasingType::EaseIn);
        ring.opacity.setKeyframe(dur, 0.0, EasingType::EaseIn);
        ring.labelColor = plan.secondaryColor;
        proj.layers.push_back(ring);
    }

    // 6. Strat de atmosferă/glow
    Layer fx = Layer::createDefault(LayerType::Effect,
                                    omamotion::tr("Atmosferă Studio", "Studio Glow"),
                                    proj.width, proj.height);
    fx.startTime = 0.0;
    fx.duration = dur;
    fx.glow.baseValue = 16.0;
    fx.contrast.baseValue = 10.0;
    fx.opacity.baseValue = 50.0;
    fx.blendMode = BlendMode::Add;
    proj.layers.push_back(fx);

    // 7. Fundal AI (salvat în cache local ca PNG pentru a fi referențiat prin mediaPath)
    if (!bgImage.isNull()) {
        QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (cacheDir.isEmpty()) cacheDir = QDir::tempPath();
        cacheDir += QStringLiteral("/omamotion_ai");
        QDir().mkpath(cacheDir);
        const QString filePath = cacheDir + QStringLiteral("/backdrop_%1.png")
                                                .arg(QUuid::createUuid().toString(QUuid::WithoutBraces).left(10));
        if (bgImage.save(filePath, "PNG")) {
            Layer bg = Layer::createDefault(LayerType::Image,
                                            omamotion::tr("Fundal Fantasi AI", "Fantasi AI Backdrop"),
                                            proj.width, proj.height);
            bg.mediaPath = filePath;
            bg.startTime = 0.0;
            bg.duration = dur;
            bg.posX.baseValue = cx;
            bg.posY.baseValue = cy;
            // Ken Burns lent pe fundal
            bg.scaleX.setKeyframe(0.0, 102.0, EasingType::EasyEase);
            bg.scaleX.setKeyframe(dur, 110.0, EasingType::EasyEase);
            bg.scaleY.setKeyframe(0.0, 102.0, EasingType::EasyEase);
            bg.scaleY.setKeyframe(dur, 110.0, EasingType::EasyEase);
            bg.opacity.baseValue = 100.0;
            proj.layers.push_back(bg);
        }
    }

    return proj;
}

QList<FantasiModelInfo> FantasiAi::parseModelsListOutput(const QByteArray &raw) {
    QList<FantasiModelInfo> out;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);

    if (err.error == QJsonParseError::NoError && doc.isArray()) {
        struct SortRow {
            FantasiModelInfo info;
            bool preferred = false;
        };
        QList<SortRow> rows;
        for (const QJsonValue &val : doc.array()) {
            if (!val.isObject()) continue;
            const QJsonObject obj = val.toObject();
            const QString id = obj.value(QStringLiteral("id")).toString();
            const QString kind = obj.value(QStringLiteral("kind")).toString();
            const QString runtime = obj.value(QStringLiteral("runtime")).toString();
            if (!isValidRecipeId(id)) continue;

            bool isKnown = false;
            for (const char *kid : kKnownFantasiIds) {
                if (id == QLatin1String(kid)) {
                    isKnown = true;
                    break;
                }
            }
            const bool isImage = (kind == QStringLiteral("image") && isValidSdcppRuntime(runtime));
            const bool isAudio = (kind == QStringLiteral("audio"));
            if (!isKnown && !isImage && !isAudio) continue;

            FantasiModelInfo info;
            info.id = id;
            info.name = obj.value(QStringLiteral("name")).toString(id).left(100);
            info.kind = kind.isEmpty() ? (id.contains(QStringLiteral("ace-step")) ? QStringLiteral("audio") : QStringLiteral("image")) : kind;
            info.installed = obj.value(QStringLiteral("installed")).toBool(false);
            info.supportsEdit = obj.value(QStringLiteral("edit")).toBool(false);
            info.vulkan = (runtime == QStringLiteral("sdcpp"));
            info.best = obj.value(QStringLiteral("best")).toBool(false);
            info.downloadGib = std::round(obj.value(QStringLiteral("download_gib")).toDouble(0.0) * 10.0) / 10.0;
            rows.push_back({info, isKnown});
        }

        std::sort(rows.begin(), rows.end(), [](const SortRow &a, const SortRow &b) {
            if (a.preferred != b.preferred) return a.preferred > b.preferred;
            if (a.info.installed != b.info.installed) return a.info.installed > b.info.installed;
            if (a.info.best != b.info.best) return a.info.best > b.info.best;
            return QString::compare(a.info.name, b.info.name, Qt::CaseInsensitive) < 0;
        });

        for (const auto &r : rows) out.push_back(r.info);
        return out;
    }

    // Fallback text simplu (`omarchy models list`)
    const QString text = QString::fromUtf8(raw);
    for (const char *kid : kKnownFantasiIds) {
        const QString id = QString::fromLatin1(kid);
        if (text.contains(id)) {
            FantasiModelInfo info;
            info.id = id;
            info.name = id;
            info.kind = id.contains(QStringLiteral("ace-step")) ? QStringLiteral("audio") : QStringLiteral("image");
            info.installed = true;
            info.supportsEdit = id.contains(QStringLiteral("flux2"));
            info.vulkan = id.contains(QStringLiteral("sdcpp"));
            out.push_back(info);
        }
    }
    return out;
}

void FantasiAi::discoverModels() {
    abortDiscovery();

    if (!QFileInfo::exists(QString::fromLatin1(kOmarchyCli))) {
        emit modelsDiscovered({});
        return;
    }

    auto *proc = new QProcess(this);
    m_discoverProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_discoverTimer) m_discoverTimer->stop();
        if (m_discoverProc != proc) {
            proc->deleteLater();
            return;
        }
        const QByteArray raw = proc->readAllStandardOutput();
        m_discoverProc = nullptr;
        proc->deleteLater();
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            emit modelsDiscovered({});
            return;
        }
        emit modelsDiscovered(parseModelsListOutput(raw));
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        if (m_discoverTimer) m_discoverTimer->stop();
        if (m_discoverProc != proc) return;
        m_discoverProc = nullptr;
        proc->deleteLater();
        emit modelsDiscovered({});
    });

    m_discoverTimer->start(15000);
    proc->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("list"), QStringLiteral("--json")});
}

bool FantasiAi::readLocalApiKey(QString &outKey, QString &outErr) {
    outKey.clear();
    const QString keyPath = QDir::homePath() + QStringLiteral("/.config/omarchy/agent-local/key");
    const QByteArray encoded = QFile::encodeName(keyPath);
    const int fd = ::open(encoded.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
        outErr = omamotion::tr("Nu s-a putut deschide cheia locală omarchy-local-ai.",
                               "Could not open the local omarchy-local-ai key.");
        return false;
    }

    struct stat st {};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != ::getuid() ||
        (st.st_mode & 0077) != 0 || st.st_size <= 0 || st.st_size > 4096) {
        ::close(fd);
        outErr = omamotion::tr("Verifică permisiunile cheii locale (~/.config/omarchy/agent-local/key).",
                               "Check permissions on the local model key.");
        return false;
    }

    QByteArray buf(static_cast<qsizetype>(st.st_size), Qt::Uninitialized);
    qsizetype totalRead = 0;
    while (totalRead < buf.size()) {
        const ssize_t n = ::read(fd, buf.data() + totalRead, static_cast<size_t>(buf.size() - totalRead));
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            outErr = omamotion::tr("Nu s-a putut citi cheia locală omarchy-local-ai.",
                                   "Could not read the local omarchy-local-ai key.");
            return false;
        }
        if (n == 0) break;
        totalRead += n;
    }
    ::close(fd);
    buf.truncate(totalRead);

    const QString val = QString::fromUtf8(buf).trimmed();
    if (val.isEmpty()) {
        outErr = omamotion::tr("Cheia locală omarchy-local-ai este goală.",
                               "The local omarchy-local-ai key is empty.");
        return false;
    }
    for (QChar c : val) {
        const ushort uc = c.unicode();
        if (uc < 0x20 || uc > 0x7E) {
            outErr = omamotion::tr("Configurarea cheii locale omarchy-local-ai este invalidă.",
                                   "The local omarchy-local-ai key configuration is invalid.");
            return false;
        }
    }
    outKey = val;
    return true;
}

QNetworkRequest FantasiAi::makeLoopbackRequest(const QString &path, const QString &bearerKey) const {
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(QStringLiteral("127.0.0.1"));
    url.setPort(m_port);
    url.setPath(QStringLiteral("/sdcpp/v1/") + path);

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(15000);
    if (!bearerKey.isEmpty()) {
        req.setRawHeader("Authorization", QByteArrayLiteral("Bearer ") + bearerKey.toUtf8());
    }
    return req;
}

void FantasiAi::generateBackdrop(const QString &recipeId, const QString &promptRoOrEn,
                                 int width, int height) {
    if (m_state != State::Idle) {
        emit failed(omamotion::tr("O generare Fantasi GPU este deja în curs.",
                                  "A local Fantasi GPU generation is already running."));
        return;
    }
    if (!isValidRecipeId(recipeId)) {
        emit failed(omamotion::tr("Identificator de model Fantasi invalid.",
                                  "Invalid Fantasi model identifier."));
        return;
    }
    const QString cleanPrompt = promptRoOrEn.trimmed();
    if (cleanPrompt.isEmpty()) {
        emit failed(omamotion::tr("Introdu un prompt înainte de a genera fundalul.",
                                  "Enter a prompt before generating a backdrop."));
        return;
    }
    if (width < 64 || width > 2048 || height < 64 || height > 2048) {
        emit failed(omamotion::tr("Dimensiunile fundalului sunt în afara intervalului permis.",
                                  "Requested backdrop dimensions are out of range."));
        return;
    }
    if (!QFileInfo::exists(QString::fromLatin1(kOmarchyCli))) {
        emit failed(omamotion::tr("Instalează omarchy-local-ai pentru generarea locală GPU.",
                                  "Install omarchy-local-ai to use local GPU models."));
        return;
    }

    QString keyErr;
    if (!readLocalApiKey(m_apiKey, keyErr)) {
        emit failed(keyErr);
        return;
    }

    ++m_generation;
    m_state = State::CheckingStatus;
    m_recipeId = recipeId;
    m_usedPromptEn = translatePromptRoToEn(cleanPrompt);
    m_width = width;
    m_height = height;
    m_seed = QRandomGenerator::global()->generate();
    m_wasActive = false;
    m_startedByUs = false;
    m_cancelRequested = false;
    m_port = 0;
    m_jobId.clear();
    m_lastProgressMsg.clear();
    m_pendingError.clear();
    m_pendingImage = QImage();
    m_readyRetries = 0;
    m_cancelDrainTicks = 0;

    emit progressMessage(omamotion::tr("Se verifică modelul local Fantasi GPU…",
                                       "Checking local Fantasi GPU model…"));

    const quint64 gen = m_generation;
    auto *proc = new QProcess(this);
    m_cmdProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, gen](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        const QByteArray raw = proc->readAllStandardOutput();
        proc->deleteLater();
        if (gen != m_generation || m_state != State::CheckingStatus) return;

        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            finishCleanup(true, QImage(),
                          omamotion::tr("Nu s-a putut citi starea modelelor locale.",
                                        "Could not read local model status."));
            return;
        }
        const QJsonObject spec = QJsonDocument::fromJson(raw).object()
                                     .value(QStringLiteral("models")).toObject()
                                     .value(m_recipeId).toObject();
        startNextStepAfterStatus(spec);
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, gen](QProcess::ProcessError) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation || m_state != State::CheckingStatus) return;
        finishCleanup(true, QImage(),
                      omamotion::tr("Nu s-a putut porni managerul de modele locale.",
                                    "Could not start local model manager."));
    });

    m_cmdTimer->start(25000);
    proc->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("status"), QStringLiteral("--json")});
}

void FantasiAi::startNextStepAfterStatus(const QJsonObject &spec) {
    const int port = spec.value(QStringLiteral("port")).toInt(-1);
    const QString expectedEndpoint = QStringLiteral("http://127.0.0.1:%1/v1").arg(port);
    if (spec.value(QStringLiteral("recipe")).toString() != m_recipeId ||
        spec.value(QStringLiteral("kind")).toString() != QStringLiteral("image") ||
        !spec.value(QStringLiteral("fits")).isBool() ||
        port < 1024 || port > 65535 ||
        spec.value(QStringLiteral("endpoint")).toString() != expectedEndpoint) {
        finishCleanup(true, QImage(),
                      omamotion::tr("Nu a fost găsit un serviciu local Fantasi compatibil.",
                                    "No compatible local Fantasi image service was found."));
        return;
    }

    if (!spec.value(QStringLiteral("fits")).toBool()) {
        finishCleanup(true, QImage(),
                      omamotion::tr("Memorie GPU/RAM insuficientă pentru acest model.",
                                    "Not enough free GPU/RAM memory for this model."));
        return;
    }

    const QString unit = spec.value(QStringLiteral("unit")).toString();
    if (unit != QStringLiteral("inactive") && unit != QStringLiteral("failed") && unit != QStringLiteral("active")) {
        finishCleanup(true, QImage(),
                      omamotion::tr("Modelul își schimbă starea. Încearcă din nou imediat.",
                                    "Model is changing state. Please retry shortly."));
        return;
    }

    m_port = port;
    m_wasActive = (unit == QStringLiteral("active"));
    if (m_wasActive) {
        startHoldProcess();
        return;
    }

    const QString containerImg = spec.value(QStringLiteral("image")).toString();
    if (!isValidContainerImage(containerImg)) {
        finishCleanup(true, QImage(),
                      omamotion::tr("Verifică runtime-ul imaginii în managerul de modele.",
                                    "Check the image runtime in the model manager."));
        return;
    }

    if (!QFileInfo::exists(QString::fromLatin1(kPodmanCli))) {
        startHoldProcess();
        return;
    }

    m_state = State::CheckingRuntime;
    const quint64 gen = m_generation;
    auto *proc = new QProcess(this);
    m_cmdProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, gen](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation || m_state != State::CheckingRuntime) return;
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            finishCleanup(true, QImage(),
                          omamotion::tr("Runtime-ul local Podman pentru acest model lipsește.",
                                        "Local Podman runtime for this model is missing."));
            return;
        }
        startHoldProcess();
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, gen](QProcess::ProcessError) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation || m_state != State::CheckingRuntime) return;
        finishCleanup(true, QImage(),
                      omamotion::tr("Nu s-a putut verifica runtime-ul local Podman.",
                                    "Cannot check local Podman runtime."));
    });

    m_cmdTimer->start(15000);
    proc->start(QString::fromLatin1(kPodmanCli),
                {QStringLiteral("image"), QStringLiteral("exists"), containerImg});
}

void FantasiAi::startHoldProcess() {
    if (m_cancelRequested) {
        finishCleanup(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
        return;
    }

    m_state = State::StartingHold;
    const quint64 gen = m_generation;
    auto *hold = new QProcess(this);
    m_holdProc = hold;
    hold->setStandardOutputFile(QProcess::nullDevice());
    hold->setStandardErrorFile(QProcess::nullDevice());

    connect(hold, &QProcess::started, this, [this, hold, gen]() {
        if (gen != m_generation || m_holdProc != hold) return;
        if (m_cancelRequested) {
            releaseHoldAndStop(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
            return;
        }
        if (m_wasActive) {
            refreshModelPort();
        } else {
            startModelProcess();
        }
    });

    connect(hold, &QProcess::errorOccurred, this, [this, hold, gen](QProcess::ProcessError) {
        if (gen != m_generation || m_holdProc != hold) return;
        if (m_state == State::StartingHold) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Nu s-a putut rezerva modelul local GPU.",
                                             "Could not reserve local GPU model."));
        }
    });

    hold->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("hold"), m_recipeId});
}

void FantasiAi::startModelProcess() {
    m_state = State::StartingModel;
    emit progressMessage(omamotion::tr("Se pornește modelul Fantasi local…",
                                       "Starting local Fantasi model…"));

    const quint64 gen = m_generation;
    auto *proc = new QProcess(this);
    m_cmdProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, gen](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        const QByteArray stdoutBytes = proc->readAllStandardOutput();
        proc->deleteLater();
        if (gen != m_generation || m_state != State::StartingModel) return;

        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Nu s-a putut porni modelul. Verifică memoria GPU liberă.",
                                             "Could not start model. Check free GPU memory."));
            return;
        }
        m_startedByUs = !stdoutBytes.contains("already running");
        if (m_cancelRequested) {
            releaseHoldAndStop(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
            return;
        }
        refreshModelPort();
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, gen](QProcess::ProcessError) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation || m_state != State::StartingModel) return;
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Nu s-a putut porni modelul local.",
                                         "Could not start local model."));
    });

    m_cmdTimer->start(180000);
    proc->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("start"), m_recipeId});
}

void FantasiAi::refreshModelPort() {
    m_state = State::RefreshingPort;
    const quint64 gen = m_generation;
    auto *proc = new QProcess(this);
    m_cmdProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, gen](int exitCode, QProcess::ExitStatus exitStatus) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        const QByteArray raw = proc->readAllStandardOutput();
        proc->deleteLater();
        if (gen != m_generation || m_state != State::RefreshingPort) return;

        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Nu s-a putut verifica portul serviciului local.",
                                             "Could not verify local service port."));
            return;
        }
        const QJsonObject spec = QJsonDocument::fromJson(raw).object()
                                     .value(QStringLiteral("models")).toObject()
                                     .value(m_recipeId).toObject();
        const int port = spec.value(QStringLiteral("port")).toInt(-1);
        const QString expectedEndpoint = QStringLiteral("http://127.0.0.1:%1/v1").arg(port);
        if (spec.value(QStringLiteral("unit")).toString() != QStringLiteral("active") ||
            !m_holdProc || m_holdProc->state() != QProcess::Running ||
            port < 1024 || port > 65535 ||
            spec.value(QStringLiteral("endpoint")).toString() != expectedEndpoint) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Nu s-a putut rezerva modelul local. Încearcă din nou.",
                                             "Could not reserve local model. Try again shortly."));
            return;
        }
        m_port = port;
        if (m_cancelRequested) {
            releaseHoldAndStop(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
            return;
        }
        probeAuthEndpoint();
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, gen](QProcess::ProcessError) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation || m_state != State::RefreshingPort) return;
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Nu s-a putut verifica portul modelului local.",
                                         "Could not query local model status."));
    });

    m_cmdTimer->start(25000);
    proc->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("status"), QStringLiteral("--json")});
}

void FantasiAi::probeAuthEndpoint() {
    m_state = State::ProbingAuth;
    const quint64 gen = m_generation;
    auto *reply = m_net.get(makeLoopbackRequest(QStringLiteral("models/status")));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        reply->deleteLater();
        if (gen != m_generation || m_state != State::ProbingAuth) return;
        if (m_cancelRequested) {
            releaseHoldAndStop(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
            return;
        }
        if (code != 401 && code != 403) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Serviciul local nu a solicitat autentificare.",
                                             "Local service did not require authentication."));
            return;
        }
        checkServiceReady();
    });
}

void FantasiAi::checkServiceReady() {
    m_state = State::CheckingReady;
    const quint64 gen = m_generation;
    auto *reply = m_net.get(makeLoopbackRequest(QStringLiteral("models/status"), m_apiKey));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->read(kMaxJsonPayloadBytes + 1);
        reply->deleteLater();
        if (gen != m_generation || m_state != State::CheckingReady) return;
        if (m_cancelRequested) {
            releaseHoldAndStop(true, QImage(), omamotion::tr("Generarea a fost oprită.", "Generation cancelled."));
            return;
        }
        if (code != 200 || raw.size() > kMaxJsonPayloadBytes) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Serviciul local a respins verificarea (HTTP %1).",
                                             "Local service rejected status check (HTTP %1).").arg(code));
            return;
        }
        const QString st = QJsonDocument::fromJson(raw).object().value(QStringLiteral("state")).toString();
        if (st == QStringLiteral("ready")) {
            submitImgGenJob();
            return;
        }
        if (m_readyRetries < 15) {
            ++m_readyRetries;
            emit progressMessage(omamotion::tr("Se încarcă modelul în VRAM…", "Loading model into VRAM…"));
            m_pollTimer->start(300);
            return;
        }
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Modelul local încă se încarcă. Încearcă din nou imediat.",
                                         "Local model is still loading. Try again shortly."));
    });
}

void FantasiAi::submitImgGenJob() {
    m_state = State::SubmittingJob;
    emit progressMessage(omamotion::tr("Se trimite cererea de generare fundal…",
                                       "Submitting backdrop generation job…"));

    QJsonObject body;
    body.insert(QStringLiteral("width"), m_width);
    body.insert(QStringLiteral("height"), m_height);
    body.insert(QStringLiteral("seed"), static_cast<qint64>(m_seed));
    body.insert(QStringLiteral("batch_count"), 1);
    body.insert(QStringLiteral("prompt"), m_usedPromptEn);
    body.insert(QStringLiteral("output_format"), QStringLiteral("png"));
    body.insert(QStringLiteral("embed_image_metadata"), false);

    const quint64 gen = m_generation;
    QNetworkRequest req = makeLoopbackRequest(QStringLiteral("img_gen"), m_apiKey);
    req.setTransferTimeout(30000);
    auto *reply = m_net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->read(kMaxJsonPayloadBytes + 1);
        reply->deleteLater();
        if (gen != m_generation || m_state != State::SubmittingJob) return;

        if (code != 200 && code != 202) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Modelul local a respins cererea (HTTP %1).",
                                             "Local model rejected request (HTTP %1).").arg(code));
            return;
        }
        const QString jobId = QJsonDocument::fromJson(raw).object().value(QStringLiteral("id")).toString();
        if (!isValidJobId(jobId)) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Identificator de job local invalid.",
                                             "Invalid local job identifier."));
            return;
        }
        m_jobId = jobId;
        if (m_cancelRequested) {
            beginCancelDrain();
            return;
        }
        m_state = State::PollingJob;
        scheduleNextPoll();
    });
}

void FantasiAi::scheduleNextPoll() {
    if (m_state == State::PollingJob && m_pollTimer) {
        m_pollTimer->start(300);
    }
}

void FantasiAi::pollJobStatus() {
    if (m_state != State::PollingJob) return;
    if (m_cancelRequested) {
        beginCancelDrain();
        return;
    }

    const quint64 gen = m_generation;
    auto *reply = m_net.get(makeLoopbackRequest(QStringLiteral("jobs/") + m_jobId, m_apiKey));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->read(kMaxJsonPayloadBytes + 1);
        reply->deleteLater();
        if (gen != m_generation || m_state != State::PollingJob) return;

        if (m_cancelRequested) {
            beginCancelDrain();
            return;
        }
        if ((code != 200 && code != 202) || raw.size() > kMaxJsonPayloadBytes) {
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Eroare la citirea progresului local (HTTP %1).",
                                             "Error polling local job (HTTP %1).").arg(code));
            return;
        }
        const QJsonObject info = QJsonDocument::fromJson(raw).object();
        const QString status = info.value(QStringLiteral("status")).toString();

        if (status == QStringLiteral("failed") || status == QStringLiteral("cancelled")) {
            m_jobId.clear();
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Generarea s-a oprit. Verifică memoria disponibilă.",
                                             "Generation stopped. Check available memory."));
            return;
        }

        if (status == QStringLiteral("completed")) {
            m_jobId.clear();
            const QJsonArray imgs = info.value(QStringLiteral("result")).toObject()
                                        .value(QStringLiteral("images")).toArray();
            if (imgs.isEmpty()) {
                releaseHoldAndStop(true, QImage(),
                                   omamotion::tr("Modelul local nu a returnat nicio imagine.",
                                                 "Local model returned no images."));
                return;
            }
            const QString b64 = imgs.first().toObject().value(QStringLiteral("b64_json")).toString();
            const QImage img = QImage::fromData(QByteArray::fromBase64(b64.toLatin1()));
            if (img.isNull()) {
                releaseHoldAndStop(true, QImage(),
                                   omamotion::tr("Imaginea generată nu a putut fi decodificată.",
                                                 "Generated image could not be decoded."));
                return;
            }
            releaseHoldAndStop(true, img, QString());
            return;
        }

        const QJsonObject progress = info.value(QStringLiteral("progress")).toObject();
        const QString stage = progress.value(QStringLiteral("stage")).toString(status);
        QString msg;
        if (stage == QStringLiteral("sampling") && progress.value(QStringLiteral("total")).toInt() > 0) {
            msg = omamotion::tr("Se generează local · pasul %1 din %2",
                                "Generating locally · step %1 of %2")
                      .arg(progress.value(QStringLiteral("completed")).toInt(0))
                      .arg(progress.value(QStringLiteral("total")).toInt());
        } else if (stage == QStringLiteral("vae_decode")) {
            msg = omamotion::tr("Se decodifică imaginea…", "Decoding image…");
        } else {
            msg = omamotion::tr("Se generează local cu Fantasi AI…", "Generating locally with Fantasi AI…");
        }
        if (msg != m_lastProgressMsg) {
            m_lastProgressMsg = msg;
            emit progressMessage(msg);
        }
        scheduleNextPoll();
    });
}

void FantasiAi::beginCancelDrain() {
    m_state = State::DrainingCancel;
    m_cancelDrainTicks = 0;

    if (m_jobId.isEmpty()) {
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Generarea a fost oprită de utilizator.",
                                         "Generation cancelled by user."));
        return;
    }

    const quint64 gen = m_generation;
    auto *reply = m_net.post(makeLoopbackRequest(QStringLiteral("jobs/") + m_jobId + QStringLiteral("/cancel"), m_apiKey),
                             QByteArrayLiteral("{}"));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const QByteArray raw = reply->read(kMaxJsonPayloadBytes + 1);
        reply->deleteLater();
        if (gen != m_generation || m_state != State::DrainingCancel) return;

        const QString status = QJsonDocument::fromJson(raw).object().value(QStringLiteral("status")).toString();
        if (status == QStringLiteral("completed") || status == QStringLiteral("cancelled") ||
            status == QStringLiteral("failed")) {
            m_jobId.clear();
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Generarea a fost oprită de utilizator.",
                                             "Generation cancelled by user."));
            return;
        }
        m_pollTimer->start(250);
    });
}

void FantasiAi::pollCancelDrain() {
    if (m_state != State::DrainingCancel) return;
    if (m_jobId.isEmpty() || m_cancelDrainTicks >= 360) {
        m_jobId.clear();
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Generarea a fost oprită de utilizator.",
                                         "Generation cancelled by user."));
        return;
    }

    ++m_cancelDrainTicks;
    const quint64 gen = m_generation;
    auto *reply = m_net.get(makeLoopbackRequest(QStringLiteral("jobs/") + m_jobId, m_apiKey));
    m_reply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        if (m_reply == reply) m_reply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->read(kMaxJsonPayloadBytes + 1);
        reply->deleteLater();
        if (gen != m_generation || m_state != State::DrainingCancel) return;

        const QString status = QJsonDocument::fromJson(raw).object().value(QStringLiteral("status")).toString();
        if ((code != 200 && code != 202) || status == QStringLiteral("completed") ||
            status == QStringLiteral("cancelled") || status == QStringLiteral("failed")) {
            m_jobId.clear();
            releaseHoldAndStop(true, QImage(),
                               omamotion::tr("Generarea a fost oprită de utilizator.",
                                             "Generation cancelled by user."));
            return;
        }
        m_pollTimer->start(250);
    });
}

void FantasiAi::releaseHoldAndStop(bool emitCompletion, const QImage &img, const QString &errMsg) {
    m_state = State::StoppingModel;
    m_pendingImage = img;
    m_pendingError = errMsg;

    terminateProcessAsync(m_holdProc);

    if (!m_startedByUs || !isValidRecipeId(m_recipeId)) {
        finishCleanup(emitCompletion, m_pendingImage, m_pendingError);
        return;
    }

    const quint64 gen = m_generation;
    auto *proc = new QProcess(this);
    m_cmdProc = proc;
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, gen, emitCompletion](int, QProcess::ExitStatus) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation) return;
        finishCleanup(emitCompletion, m_pendingImage, m_pendingError);
    });

    connect(proc, &QProcess::errorOccurred, this, [this, proc, gen, emitCompletion](QProcess::ProcessError) {
        if (m_cmdTimer) m_cmdTimer->stop();
        if (m_cmdProc == proc) m_cmdProc = nullptr;
        proc->deleteLater();
        if (gen != m_generation) return;
        finishCleanup(emitCompletion, m_pendingImage, m_pendingError);
    });

    m_cmdTimer->start(45000);
    proc->start(QString::fromLatin1(kOmarchyCli),
                {QStringLiteral("models"), QStringLiteral("stop"),
                 QStringLiteral("--unless-used"), m_recipeId});
}

void FantasiAi::finishCleanup(bool emitCompletion, const QImage &img, const QString &errMsg) {
    const QString usedPrompt = m_usedPromptEn;
    m_state = State::Idle;
    m_startedByUs = false;
    m_wasActive = false;
    m_cancelRequested = false;
    m_port = 0;
    m_apiKey.clear();
    m_jobId.clear();
    m_pendingImage = QImage();
    m_pendingError.clear();

    if (!emitCompletion || m_destroying) return;
    if (!img.isNull()) {
        emit imageReady(img, usedPrompt);
    } else if (!errMsg.isEmpty()) {
        emit failed(errMsg);
    }
}

FantasiMotionPlan FantasiAi::mergeJsonPlan(const FantasiMotionPlan &fallback, const QString &rawText) {
    FantasiMotionPlan plan = fallback;
    const QString cleaned = stripCodeFences(rawText);
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(cleaned.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return plan;
    }
    const QJsonObject obj = doc.object();
    if (obj.contains(QStringLiteral("title"))) {
        const QString t = obj.value(QStringLiteral("title")).toString().trimmed();
        if (!t.isEmpty()) plan.title = t.left(64);
    }
    if (obj.contains(QStringLiteral("subtitle"))) {
        plan.subtitle = obj.value(QStringLiteral("subtitle")).toString().trimmed().left(80);
    }
    if (obj.contains(QStringLiteral("durationSec"))) {
        plan.durationSec = std::clamp(obj.value(QStringLiteral("durationSec")).toDouble(plan.durationSec), 2.0, 120.0);
    }
    if (obj.contains(QStringLiteral("bpm"))) {
        plan.bpm = std::clamp(obj.value(QStringLiteral("bpm")).toDouble(plan.bpm), 60.0, 200.0);
    }
    if (obj.contains(QStringLiteral("accentColor"))) {
        const QColor c(obj.value(QStringLiteral("accentColor")).toString());
        if (c.isValid()) plan.accentColor = c;
    }
    if (obj.contains(QStringLiteral("secondaryColor"))) {
        const QColor c(obj.value(QStringLiteral("secondaryColor")).toString());
        if (c.isValid()) plan.secondaryColor = c;
    }
    if (obj.contains(QStringLiteral("bgPromptEn"))) {
        const QString p = obj.value(QStringLiteral("bgPromptEn")).toString().trimmed();
        if (!p.isEmpty()) plan.bgPromptEn = p;
    }
    if (obj.contains(QStringLiteral("includeRing"))) {
        plan.includeRing = obj.value(QStringLiteral("includeRing")).toBool(plan.includeRing);
    }
    if (obj.contains(QStringLiteral("includeBar"))) {
        plan.includeBar = obj.value(QStringLiteral("includeBar")).toBool(plan.includeBar);
    }
    if (obj.contains(QStringLiteral("includeLogoSlot"))) {
        plan.includeLogoSlot = obj.value(QStringLiteral("includeLogoSlot")).toBool(plan.includeLogoSlot);
    }
    if (obj.contains(QStringLiteral("textPreset"))) {
        const QString p = obj.value(QStringLiteral("textPreset")).toString().toLower();
        if (p == QStringLiteral("beatpop")) plan.textPreset = TextPreset::BeatPop;
        else if (p == QStringLiteral("glitch")) plan.textPreset = TextPreset::Glitch;
        else if (p == QStringLiteral("neonglow")) plan.textPreset = TextPreset::NeonGlow;
        else if (p == QStringLiteral("typewriter")) plan.textPreset = TextPreset::Typewriter;
        else if (p == QStringLiteral("slidezoom")) plan.textPreset = TextPreset::SlideZoom;
        else if (p == QStringLiteral("blurreveal")) plan.textPreset = TextPreset::BlurReveal;
    }
    plan.summaryRo = QStringLiteral("„%1” · %2 s · %3 BPM · %4 · %5")
                         .arg(plan.title)
                         .arg(plan.durationSec, 0, 'f', 1)
                         .arg(qRound(plan.bpm))
                         .arg(textPresetLabel(plan.textPreset))
                         .arg(plan.includeLogoSlot ? QStringLiteral("cu slot logo") : QStringLiteral("fără logo"));
    return plan;
}

void FantasiAi::planFromPromptAsync(const QString &prompt, AiBackend backend,
                                    const QString &endpointOrKey, const QString &model) {
    abortPlanRequest();
    ++m_planGeneration;
    const quint64 pgen = m_planGeneration;

    const FantasiMotionPlan fallback = parsePromptToMotionPlan(prompt);

    if (backend == AiBackend::FantasiLocal) {
        emit progressMessage(omamotion::tr("Plan generat inteligent cu motorul local Fantasi…",
                                           "Plan created with local Fantasi engine…"));
        QTimer::singleShot(0, this, [this, pgen, fallback]() {
            if (m_destroying || pgen != m_planGeneration) return;
            emit motionPlanReady(fallback);
        });
        return;
    }

    QString urlStr;
    QString usedModel = model.trimmed();
    QString bearerKey;

    if (backend == AiBackend::Gemini) {
        bearerKey = endpointOrKey.trimmed();
        if (bearerKey.isEmpty()) {
            emit progressMessage(omamotion::tr("Cheia Gemini lipsește — se folosește planificatorul inteligent offline.",
                                               "Missing Gemini key — using offline smart planner."));
            QTimer::singleShot(0, this, [this, pgen, fallback]() {
                if (m_destroying || pgen != m_planGeneration) return;
                emit motionPlanReady(fallback);
            });
            return;
        }
        urlStr = QStringLiteral("https://generativelanguage.googleapis.com/v1beta/openai/chat/completions");
        if (usedModel.isEmpty()) usedModel = QStringLiteral("gemini-2.5-flash");
    } else {
        urlStr = endpointOrKey.trimmed();
        if (urlStr.isEmpty()) {
            urlStr = QStringLiteral("http://127.0.0.1:11434/v1/chat/completions");
        } else if (!urlStr.endsWith(QStringLiteral("/chat/completions"))) {
            if (urlStr.endsWith(QLatin1Char('/'))) urlStr.chop(1);
            urlStr += urlStr.endsWith(QStringLiteral("/v1"))
                          ? QStringLiteral("/chat/completions")
                          : QStringLiteral("/v1/chat/completions");
        }
        if (usedModel.isEmpty()) usedModel = QStringLiteral("llama3.2");
    }

    emit progressMessage(omamotion::tr("Se construiește planul AI…", "Building AI motion plan…"));

    const QString sysPrompt = QStringLiteral(
        "Return ONLY valid JSON with keys: title, subtitle, durationSec (number 2..120), "
        "bpm (number 60..200), textPreset (one of: NeonGlow, BeatPop, Glitch, Typewriter, SlideZoom, BlurReveal), "
        "accentColor (hex #RRGGBB), secondaryColor (hex #RRGGBB), bgPromptEn (English visual backdrop prompt with no text), "
        "includeRing (bool), includeBar (bool), includeLogoSlot (bool).");

    QJsonArray messages;
    messages.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("system")},
                                {QStringLiteral("content"), sysPrompt}});
    messages.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                                {QStringLiteral("content"), prompt}});

    QJsonObject payload;
    payload.insert(QStringLiteral("model"), usedModel);
    payload.insert(QStringLiteral("messages"), messages);
    payload.insert(QStringLiteral("temperature"), 0.4);

    QNetworkRequest req{QUrl(urlStr)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(15000);
    if (!bearerKey.isEmpty()) {
        req.setRawHeader("Authorization", QByteArrayLiteral("Bearer ") + bearerKey.toUtf8());
    }

    auto *reply = m_planNet.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_planReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, pgen, fallback]() {
        if (m_planReply == reply) m_planReply = nullptr;
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = reply->readAll();
        reply->deleteLater();
        if (m_destroying || pgen != m_planGeneration) return;

        if (code < 200 || code >= 300 || raw.isEmpty()) {
            emit progressMessage(omamotion::tr("Serviciul AI extern nu a răspuns — fallback inteligent local activat.",
                                               "External AI unavailable — local smart fallback used."));
            emit motionPlanReady(fallback);
            return;
        }

        const QJsonObject root = QJsonDocument::fromJson(raw).object();
        const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
        QString content;
        if (!choices.isEmpty()) {
            content = choices.first().toObject()
                          .value(QStringLiteral("message")).toObject()
                          .value(QStringLiteral("content")).toString();
        }
        emit motionPlanReady(content.isEmpty() ? fallback : mergeJsonPlan(fallback, content));
    });
}

void FantasiAi::cancel() {
    abortPlanRequest();
    ++m_planGeneration;
    abortDiscovery();

    if (m_state == State::Idle || m_state == State::DrainingCancel || m_state == State::StoppingModel) {
        return;
    }

    m_cancelRequested = true;
    ++m_generation;
    if (m_pollTimer) m_pollTimer->stop();
    if (m_cmdTimer) m_cmdTimer->stop();

    if (m_reply) {
        QNetworkReply *r = m_reply;
        m_reply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }

    if (m_cmdProc) {
        if (m_state == State::StartingModel) {
            m_startedByUs = true;
        }
        terminateProcessSync(m_cmdProc);
    }

    emit progressMessage(omamotion::tr("Se oprește operațiunea Fantasi AI…",
                                       "Stopping Fantasi AI operation…"));

    if (!m_jobId.isEmpty() && m_port >= 1024 && m_port <= 65535 && !m_apiKey.isEmpty()) {
        beginCancelDrain();
    } else {
        releaseHoldAndStop(true, QImage(),
                           omamotion::tr("Generarea a fost oprită de utilizator.",
                                         "Generation cancelled by user."));
    }
}

} // namespace omamotion
