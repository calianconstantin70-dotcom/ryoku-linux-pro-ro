#include "export_dialog.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QMetaObject>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>

namespace omamotion {

ExportDialog::ExportDialog(MotionProject *project, Compositor *compositor, QWidget *parent)
    : QDialog(parent), m_project(project), m_compositor(compositor) {
    setWindowTitle(tr("Export Video Profesional — OmaMotion", "Professional Video Export — OmaMotion"));
    resize(520, 390);
    setStyleSheet(omaMotionStyleSheet());

    auto *root = new QVBoxLayout(this);
    root->setSpacing(10);

    auto *title = new QLabel(tr("Randare Rapidă FFmpeg (VAAPI AMD / CPU)", "Fast FFmpeg Render (AMD VAAPI / CPU)"));
    title->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700; color: #E7EDF7;"));
    root->addWidget(title);

    auto *form = new QFormLayout;
    form->setSpacing(8);

    m_formatCombo = new QComboBox;
    m_formatCombo->addItem(tr("MP4 (H.264 — Universal)", "MP4 (H.264 — Universal)"), static_cast<int>(ExportFormat::Mp4H264));
    m_formatCombo->addItem(tr("MP4 (H.265 / HEVC — Compact)", "MP4 (H.265 / HEVC — Compact)"), static_cast<int>(ExportFormat::Mp4H265));
    m_formatCombo->addItem(tr("WebM (VP9 — Fundal Transparent Alpha!)", "WebM (VP9 — Alpha Transparency!)"), static_cast<int>(ExportFormat::WebmAlpha));
    m_formatCombo->addItem(tr("MOV (Apple ProRes 4444)", "MOV (Apple ProRes 4444)"), static_cast<int>(ExportFormat::MovProRes));
    m_formatCombo->addItem(tr("GIF Animat (Paletă Optimă)", "Animated GIF (Optimal Palette)"), static_cast<int>(ExportFormat::Gif));
    form->addRow(tr("Format:", "Format:"), m_formatCombo);

    m_resCombo = new QComboBox;
    m_resCombo->addItem(QStringLiteral("720p (1280×720)"), QSize(1280, 720));
    m_resCombo->addItem(QStringLiteral("1080p Full HD (1920×1080)"), QSize(1920, 1080));
    m_resCombo->addItem(QStringLiteral("4K Ultra HD (3840×2160)"), QSize(3840, 2160));
    m_resCombo->setCurrentIndex(1);
    form->addRow(tr("Rezoluție:", "Resolution:"), m_resCombo);

    m_fpsCombo = new QComboBox;
    m_fpsCombo->addItem(QStringLiteral("24 FPS (Cinema)"), 24);
    m_fpsCombo->addItem(QStringLiteral("30 FPS"), 30);
    m_fpsCombo->addItem(QStringLiteral("60 FPS (Fluid)"), 60);
    m_fpsCombo->setCurrentIndex(2);
    form->addRow(tr("Cadre / sec:", "Frame Rate:"), m_fpsCombo);

    m_crfSpin = new QSpinBox;
    m_crfSpin->setRange(10, 35);
    m_crfSpin->setValue(18);
    form->addRow(tr("Calitate (CRF, mic = mai bun):", "Quality (CRF, lower = better):"), m_crfSpin);

    const bool vaapiOk = VideoExporter::isVaapiAvailable();
    m_vaapiCheck = new QCheckBox(vaapiOk
                                     ? tr("Accelerare hardware AMD VAAPI (detectată • opencl-amd neatins)",
                                          "AMD VAAPI hardware acceleration (detected • opencl-amd untouched)")
                                     : tr("Accelerare hardware AMD VAAPI (indisponibilă — se folosește CPU)",
                                          "AMD VAAPI hardware acceleration (unavailable — CPU fallback)"));
    m_vaapiCheck->setChecked(vaapiOk);
    m_vaapiCheck->setEnabled(vaapiOk);
    form->addRow(QString(), m_vaapiCheck);

    m_audioCheck = new QCheckBox(tr("Include stratul Audio (dacă există)", "Include Audio layer (if present)"));
    m_audioCheck->setChecked(true);
    form->addRow(QString(), m_audioCheck);

    auto *pathRow = new QHBoxLayout;
    const QString vidDir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    const QString defaultDir = vidDir.isEmpty() ? QDir::homePath() : vidDir;
    m_pathEdit = new QLineEdit(defaultDir + QStringLiteral("/omamotion-export.mp4"));
    auto *browseBtn = new QPushButton(tr("Răsfoiește...", "Browse..."));
    pathRow->addWidget(m_pathEdit, 1);
    pathRow->addWidget(browseBtn);
    form->addRow(tr("Fișier ieșire:", "Output file:"), pathRow);

    root->addLayout(form);

    m_progress = new QProgressBar;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    root->addWidget(m_progress);

    m_statusLbl = new QLabel(tr("Gata de randare.", "Ready to render."));
    m_statusLbl->setStyleSheet(QStringLiteral("color: #A7B1C1; font-size: 11px;"));
    root->addWidget(m_statusLbl);

    auto *btns = new QHBoxLayout;
    btns->addStretch(1);
    m_cancelBtn = new QPushButton(tr("Închide", "Close"));
    m_exportBtn = new QPushButton(tr("Exportă Video", "Export Video"));
    m_exportBtn->setObjectName(QStringLiteral("accentGreen"));
    btns->addWidget(m_cancelBtn);
    btns->addWidget(m_exportBtn);
    root->addLayout(btns);

    connect(browseBtn, &QPushButton::clicked, this, &ExportDialog::browseOutput);
    connect(m_formatCombo, &QComboBox::currentIndexChanged, this, &ExportDialog::updateExtension);
    connect(m_exportBtn, &QPushButton::clicked, this, &ExportDialog::startExport);
    connect(m_cancelBtn, &QPushButton::clicked, this, &ExportDialog::cancelExport);
}

ExportDialog::~ExportDialog() {
    m_cancelFlag.store(true);
}

void ExportDialog::updateExtension() {
    const auto fmt = static_cast<ExportFormat>(m_formatCombo->currentData().toInt());
    QString ext = QStringLiteral(".mp4");
    switch (fmt) {
    case ExportFormat::Mp4H264:
    case ExportFormat::Mp4H265:   ext = QStringLiteral(".mp4"); break;
    case ExportFormat::WebmAlpha: ext = QStringLiteral(".webm"); break;
    case ExportFormat::MovProRes: ext = QStringLiteral(".mov"); break;
    case ExportFormat::Gif:       ext = QStringLiteral(".gif"); break;
    }
    QString cur = m_pathEdit->text();
    const int dot = cur.lastIndexOf(QLatin1Char('.'));
    if (dot > cur.lastIndexOf(QLatin1Char('/'))) cur = cur.left(dot) + ext;
    else cur += ext;
    m_pathEdit->setText(cur);
}

void ExportDialog::browseOutput() {
    const QString out = QFileDialog::getSaveFileName(this, tr("Salvează export video", "Save video export"), m_pathEdit->text());
    if (!out.isEmpty()) m_pathEdit->setText(out);
}

void ExportDialog::cancelExport() {
    if (m_running) {
        m_cancelFlag.store(true);
        m_statusLbl->setText(tr("Se oprește randarea...", "Stopping render..."));
        return;
    }
    reject();
}

void ExportDialog::startExport() {
    if (m_running || !m_project || !m_compositor) return;
    ExportSettings s;
    s.outputPath = m_pathEdit->text().trimmed();
    if (s.outputPath.isEmpty()) return;
    s.format = static_cast<ExportFormat>(m_formatCombo->currentData().toInt());
    const QSize sz = m_resCombo->currentData().toSize();
    s.width = sz.width();
    s.height = sz.height();
    s.fps = m_fpsCombo->currentData().toInt();
    s.crf = m_crfSpin->value();
    s.useVaapi = m_vaapiCheck->isChecked();
    s.includeAudio = m_audioCheck->isChecked();
    s.durationSec = m_project->duration;

    // Găsește primul strat audio vizibil
    for (const auto &l : m_project->layers) {
        if (l.type == LayerType::Audio && l.visible && !l.mediaPath.isEmpty()) {
            s.audioPath = l.mediaPath;
            s.audioVolume = l.volume;
            break;
        }
    }

    const MotionProject projectCopy = *m_project;
    const bool transparent = (s.format == ExportFormat::WebmAlpha);
    m_cancelFlag.store(false);
    m_running = true;
    m_exportBtn->setEnabled(false);
    m_cancelBtn->setText(tr("Oprește", "Cancel"));
    m_progress->setValue(0);
    m_statusLbl->setText(tr("Se inițializează FFmpeg...", "Initializing FFmpeg..."));

    auto future = QtConcurrent::run([this, s, projectCopy, transparent]() {
        Compositor workerComp;
        QString err;
        const bool ok = m_exporter.exportSync(
            s,
            [&](double t) {
                return workerComp.renderFrame(projectCopy, t, s.width, s.height, transparent);
            },
            [this](int cur, int total, const QString &msg) {
                const int pct = (total > 0) ? (cur * 100 / total) : 0;
                QMetaObject::invokeMethod(this, [this, pct, msg]() {
                    m_progress->setValue(pct);
                    m_statusLbl->setText(msg);
                }, Qt::QueuedConnection);
            },
            &err,
            &m_cancelFlag);

        QMetaObject::invokeMethod(this, [this, ok, err, outPath = s.outputPath]() {
            m_running = false;
            m_exportBtn->setEnabled(true);
            m_cancelBtn->setText(tr("Închide", "Close"));
            if (ok) {
                m_progress->setValue(100);
                m_statusLbl->setText(tr("Export finalizat cu succes!", "Export completed successfully!"));
                QMessageBox::information(this, tr("OmaMotion — Export reușit", "OmaMotion — Export Complete"),
                                         tr("Videoclipul a fost salvat în:\n%1", "Video saved to:\n%1").arg(outPath));
            } else {
                m_statusLbl->setText(tr("Eroare / Anulat: %1", "Error / Cancelled: %1").arg(err));
                if (!m_cancelFlag.load()) {
                    QMessageBox::warning(this, tr("Eroare export", "Export error"), err);
                }
            }
        }, Qt::QueuedConnection);
    });
    (void)future;
}

} // namespace omamotion
