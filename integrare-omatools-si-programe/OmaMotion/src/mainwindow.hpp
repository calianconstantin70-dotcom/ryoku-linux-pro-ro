#pragma once

#include "audio_sync.hpp"
#include "compositor.hpp"
#include "curve_editor.hpp"
#include "fantasi_ai.hpp"
#include "model.hpp"
#include "preview_widget.hpp"
#include "timeline_widget.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>

namespace omamotion {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void setPlayTime(double t);
    void togglePlayback();
    bool openProjectFile(const QString &path);
    void toggleLanguage();

    // Expuse pentru teste QtTest / smoke check
    MotionProject &project() { return m_project; }
    PreviewWidget *previewWidget() const { return m_preview; }
    TimelineWidget *timelineWidget() const { return m_timeline; }

private slots:
    void onNewProject();
    void onLoadDemo();
    void onOpenProject();
    void onSaveProject();
    void onSaveProjectAs();
    void onExportVideo();
    void onCompSettings();
    void onUndo();
    void onRedo();

    void onAddLayer(LayerType type);
    void onImportMedia(LayerType type);
    void onDeleteSelectedLayer();
    void onDuplicateSelectedLayer();
    void onMoveLayerOrder(int delta);
    void onToggleKeyframe(PropId prop);
    void onJumpKeyframe(int dir);

    void onLayerSelected(const QString &id);
    void onLayerMovedOnCanvas(const QString &id, double x, double y, bool commitUndo);
    void onTimelineModified(bool pushUndo);
    void onPlayTick();

    void onApplyTextPreset(TextPreset preset);
    void onRunFantasiPlan();
    void onGenerateFantasiBackdrop();
    void onAnalyzeAudioBeatSync();

private:
    void buildUi();
    void rebuildMenus();
    void retranslateUi();
    void pushUndoSnapshot();
    void syncInspectorFromLayer();
    void applyInspectorToLayer();
    void updateTimeReadout();
    void updateStatus(const QString &msg);
    Layer *selectedLayer();

    MotionProject m_project;
    QString m_currentFilePath;
    QString m_selectedLayerId;
    double m_timeSec = 0.0;
    bool m_playing = false;
    bool m_updatingInspector = false;

    QVector<MotionProject> m_undoStack;
    QVector<MotionProject> m_redoStack;

    Compositor m_compositor;
    FantasiAi m_fantasi;
    QTimer m_playTimer;

    // Top Studio Bar
    QPushButton *m_langBtn = nullptr;
    QPushButton *m_playBtn = nullptr;
    QPushButton *m_exportTopBtn = nullptr;
    QLabel *m_timeLbl = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_statusLbl = nullptr;
    QPushButton *m_guidesBtn = nullptr;
    QPushButton *m_safeBtn = nullptr;
    QPushButton *m_alphaBtn = nullptr;
    QComboBox *m_zoomCombo = nullptr;

    // Central widgets
    PreviewWidget *m_preview = nullptr;
    TimelineWidget *m_timeline = nullptr;
    QTabWidget *m_rightTabs = nullptr;

    // Inspector widgets (Tab 1: Proprietăți / Transformări)
    QLineEdit *m_layerNameEdit = nullptr;
    QDoubleSpinBox *m_startSpin = nullptr;
    QDoubleSpinBox *m_durSpin = nullptr;
    QDoubleSpinBox *m_posXSpin = nullptr;
    QDoubleSpinBox *m_posYSpin = nullptr;
    QDoubleSpinBox *m_scaleXSpin = nullptr;
    QDoubleSpinBox *m_scaleYSpin = nullptr;
    QDoubleSpinBox *m_rotSpin = nullptr;
    QDoubleSpinBox *m_opacitySpin = nullptr;
    QDoubleSpinBox *m_anchorXSpin = nullptr;
    QDoubleSpinBox *m_anchorYSpin = nullptr;
    QComboBox *m_blendCombo = nullptr;
    QComboBox *m_easingCombo = nullptr;
    CurveEditorWidget *m_curveEditor = nullptr;
    QLineEdit *m_textEdit = nullptr;
    QSpinBox *m_fontSizeSpin = nullptr;
    QComboBox *m_shapeCombo = nullptr;
    QPushButton *m_textColorBtn = nullptr;
    QPushButton *m_glowColorBtn = nullptr;

    // Tab 2: Efecte, Masci & Titluri
    QDoubleSpinBox *m_blurSpin = nullptr;
    QDoubleSpinBox *m_glowSpin = nullptr;
    QDoubleSpinBox *m_contrastSpin = nullptr;
    QDoubleSpinBox *m_satSpin = nullptr;
    QDoubleSpinBox *m_brightSpin = nullptr;
    QCheckBox *m_chromaCheck = nullptr;
    QDoubleSpinBox *m_chromaTolSpin = nullptr;
    QCheckBox *m_shadowCheck = nullptr;
    QDoubleSpinBox *m_shadowBlurSpin = nullptr;
    QCheckBox *m_bgRemoveCheck = nullptr;
    QComboBox *m_maskShapeCombo = nullptr;
    QDoubleSpinBox *m_maskFeatherSpin = nullptr;
    QCheckBox *m_maskInvertCheck = nullptr;

    // Tab 3: Fantasi AI & Audio Beat Sync
    QComboBox *m_aiBackendCombo = nullptr;
    QComboBox *m_fantasiModelCombo = nullptr;
    QLineEdit *m_aiEndpointEdit = nullptr;
    QPlainTextEdit *m_aiPromptEdit = nullptr;
    QPushButton *m_aiPlanBtn = nullptr;
    QPushButton *m_aiBgBtn = nullptr;
    QLabel *m_aiStatusLbl = nullptr;
    QLabel *m_beatInfoLbl = nullptr;
    QDoubleSpinBox *m_beatScaleSpin = nullptr;
    QDoubleSpinBox *m_beatGlowSpin = nullptr;
    QPushButton *m_beatSyncBtn = nullptr;
    QPushButton *m_audioImportBtn = nullptr;
};

} // namespace omamotion
