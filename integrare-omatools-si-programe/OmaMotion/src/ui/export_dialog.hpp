#pragma once

#include "compositor.hpp"
#include "model.hpp"
#include "video_exporter.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <atomic>

namespace omamotion {

class ExportDialog : public QDialog {
    Q_OBJECT
public:
    explicit ExportDialog(MotionProject *project, Compositor *compositor, QWidget *parent = nullptr);
    ~ExportDialog() override;

private slots:
    void browseOutput();
    void updateExtension();
    void startExport();
    void cancelExport();

private:
    MotionProject *m_project = nullptr;
    Compositor *m_compositor = nullptr;
    VideoExporter m_exporter;
    std::atomic<bool> m_cancelFlag{false};
    bool m_running = false;

    QComboBox *m_formatCombo = nullptr;
    QComboBox *m_resCombo = nullptr;
    QComboBox *m_fpsCombo = nullptr;
    QSpinBox *m_crfSpin = nullptr;
    QCheckBox *m_vaapiCheck = nullptr;
    QCheckBox *m_audioCheck = nullptr;
    QLineEdit *m_pathEdit = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_statusLbl = nullptr;
    QPushButton *m_exportBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;
};

} // namespace omamotion
