#pragma once

#include "audio_sync.hpp"
#include "compositor.hpp"
#include "curve_editor.hpp"
#include "fantasi_ai.hpp"
#include "layer_list_widget.hpp"
#include "model.hpp"
#include "preview_widget.hpp"
#include "studio_slider.hpp"
#include "timeline_widget.hpp"
#include "undo_commands.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>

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
    void setInspectorTab(int index);
    void selectLayer(const QString &id) { onLayerSelected(id); }

    // Expuse pentru teste QtTest / capturi headless
    MotionProject &project() { return m_project; }
    QUndoStack *undoStack() const { return m_undoStack; }
    PreviewWidget *previewWidget() const { return m_preview; }
    TimelineWidget *timelineWidget() const { return m_timeline; }
    LayerListWidget *layerListWidget() const { return m_layerList; }
    Compositor *compositor() { return &m_compositor; }
    QTabWidget *rightTabs() const { return m_rightTabs; }

    // Mutators publici pentru verificare undo/redo programatică
    void addLayerWithUndo(LayerType type);
    void removeLayerWithUndo(const QString &layerId);
    void duplicateLayerWithUndo(const QString &layerId);
    void reorderLayerWithUndo(const QString &layerId, int delta);
    void renameLayerWithUndo(const QString &layerId, const QString &newName);
    void toggleLayerFlagWithUndo(const QString &layerId, LayerFlag flag);
    void changeBlendModeWithUndo(const QString &layerId, BlendMode mode);
    void toggleKeyframeWithUndo(const QString &layerId, PropId prop);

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
    void onLayerDragStarted(const QString &id);
    void onLayerMovedOnCanvas(const QString &id, double x, double y, bool commitUndo);
    void onClipTimingCommitted(const QString &id, double oldStart, double oldDur, double newStart, double newDur);
    void onKeyframeMoveCommitted(const QString &id, double oldTime, double newTime);
    void onPlayTick();

    void onApplyTextPreset(TextPreset preset);
    void onRunFantasiPlan();
    void onGenerateFantasiBackdrop();
    void onAnalyzeAudioBeatSync();

private:
    UndoContext makeUndoContext();
    void buildUi();
    void retranslateUi();
    void syncAllViews(bool refreshPreview = true);
    void syncInspectorFromLayer();
    void beginLayerEdit();
    void commitLayerEdit(const QString &label);
    void applyTrackValueLive(PropId prop, double v);
    void commitTrackValue(PropId prop, const QString &label);
    void commitEffectsEdit(const QString &label);
    void updateTimeReadout();
    void updateStatus(const QString &msg);
    void updateUndoButtons();
    Layer *selectedLayer();

    MotionProject m_project;
    QString m_currentFilePath;
    QString m_selectedLayerId;
    double m_timeSec = 0.0;
    bool m_playing = false;
    bool m_updatingInspector = false;

    QUndoStack *m_undoStack = nullptr;
    Layer m_pendingLayerBefore;
    bool m_hasPendingLayer = false;
    PropertyTrack m_pendingTrackBefore;
    PropId m_pendingTrackProp = PropId::PosX;
    bool m_hasPendingTrack = false;
    LayerEffects m_pendingFxBefore;
    bool m_hasPendingFx = false;

    Compositor m_compositor;
    FantasiAi m_fantasi;
    QTimer m_playTimer;

    // Top Studio Bar
    QPushButton *m_langBtn = nullptr;
    QPushButton *m_playBtn = nullptr;
    QPushButton *m_exportTopBtn = nullptr;
    QPushButton *m_compBtn = nullptr;
    QToolButton *m_undoBtn = nullptr;
    QToolButton *m_redoBtn = nullptr;
    QLabel *m_timeLbl = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_statusLbl = nullptr;
    QLabel *m_undoCountLbl = nullptr;
    QPushButton *m_guidesBtn = nullptr;
    QPushButton *m_safeBtn = nullptr;
    QPushButton *m_alphaBtn = nullptr;
    QComboBox *m_zoomCombo = nullptr;

    // Central widgets
    LayerListWidget *m_layerList = nullptr;
    PreviewWidget *m_preview = nullptr;
    TimelineWidget *m_timeline = nullptr;
    QTabWidget *m_rightTabs = nullptr;

    // Tab 1: Strat & Transformări
    QLineEdit *m_layerNameEdit = nullptr;
    QDoubleSpinBox *m_startSpin = nullptr;
    QDoubleSpinBox *m_durSpin = nullptr;
    StudioSlider *m_posXSlider = nullptr;
    StudioSlider *m_posYSlider = nullptr;
    StudioSlider *m_scaleXSlider = nullptr;
    StudioSlider *m_scaleYSlider = nullptr;
    StudioSlider *m_rotSlider = nullptr;
    StudioSlider *m_opacitySlider = nullptr;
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

    // Tab 2: Efecte & Titluri
    StudioSlider *m_blurSlider = nullptr;
    StudioSlider *m_glowSlider = nullptr;
    StudioSlider *m_contrastSlider = nullptr;
    StudioSlider *m_satSlider = nullptr;
    StudioSlider *m_brightSlider = nullptr;

    // Classic FX
    QCheckBox *m_chromaCheck = nullptr;
    StudioSlider *m_chromaTolSlider = nullptr;
    QCheckBox *m_shadowCheck = nullptr;
    StudioSlider *m_shadowBlurSlider = nullptr;
    QCheckBox *m_bgRemoveCheck = nullptr;
    QComboBox *m_maskShapeCombo = nullptr;
    StudioSlider *m_maskFeatherSlider = nullptr;
    QCheckBox *m_maskInvertCheck = nullptr;

    // 6 NEW Studio FX
    QCheckBox *m_caCheck = nullptr;
    StudioSlider *m_caXSlider = nullptr;
    StudioSlider *m_caYSlider = nullptr;

    QCheckBox *m_grainCheck = nullptr;
    StudioSlider *m_grainStrengthSlider = nullptr;
    StudioSlider *m_grainSizeSlider = nullptr;

    QCheckBox *m_vignetteCheck = nullptr;
    StudioSlider *m_vignetteIntensitySlider = nullptr;
    StudioSlider *m_vignetteSoftnessSlider = nullptr;
    QPushButton *m_vignetteTintBtn = nullptr;

    QCheckBox *m_mblurCheck = nullptr;
    StudioSlider *m_mblurAngleSlider = nullptr;
    StudioSlider *m_mblurDistSlider = nullptr;

    QCheckBox *m_halationCheck = nullptr;
    StudioSlider *m_halationThreshSlider = nullptr;
    StudioSlider *m_halationRadSlider = nullptr;
    StudioSlider *m_halationIntSlider = nullptr;
    QPushButton *m_halationTintBtn = nullptr;

    QCheckBox *m_duotoneCheck = nullptr;
    StudioSlider *m_duotoneMixSlider = nullptr;
    QPushButton *m_duotoneShadowsBtn = nullptr;
    QPushButton *m_duotoneHighlightsBtn = nullptr;

    // Tab 3: Fantasi AI (Local-only!) & Beat Sync
    QComboBox *m_fantasiModelCombo = nullptr;
    QPlainTextEdit *m_aiPromptEdit = nullptr;
    QPushButton *m_aiPlanBtn = nullptr;
    QPushButton *m_aiBgBtn = nullptr;
    QLabel *m_aiStatusLbl = nullptr;
    QLabel *m_beatInfoLbl = nullptr;
    StudioSlider *m_beatScaleSlider = nullptr;
    StudioSlider *m_beatGlowSlider = nullptr;
    QPushButton *m_beatSyncBtn = nullptr;
    QPushButton *m_audioImportBtn = nullptr;
};

} // namespace omamotion
