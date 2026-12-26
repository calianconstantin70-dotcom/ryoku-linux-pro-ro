#pragma once

#include "doc_model.hpp"
#include "i18n.hpp"
#include "local_writing_ai.hpp"
#include "page_canvas.hpp"
#include "spellcheck.hpp"

#include <QMainWindow>

class QComboBox;
class QFontComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QSplitter;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace omaword {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

    bool openFile(const QString &path);
    bool saveFile(const QString &path = {});
    void loadRichSampleDocument();
    void setLanguage(Lang lang);
    PageCanvas *canvas() const { return m_canvasHost->editor(); }
    void setAiPanelVisible(bool visible);
    void setOutlinePanelVisible(bool visible);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onNewDocument();
    void onOpenDocument();
    void onSaveDocument();
    void onSaveAsDocument();
    void onExportPdf();
    void onPrintDocument();
    void onToggleLanguage();
    void onToggleFocusMode();
    void onTogglePaperTheme();
    void onToggleOutline();
    void onToggleAiPanel();
    void onStyleChanged(int index);
    void onFontFamilyChanged(const QFont &f);
    void onFontSizeChanged(const QString &text);
    void onTextColor();
    void onHighlightColor();
    void onAlignment(Qt::Alignment a);
    void onLineSpacingChanged(int index);
    void onToggleBulletList();
    void onToggleNumberedList();
    void onInsertTable();
    void onInsertOrResizeImage();
    void onEditHeaderFooter();
    void onToggleFindBar();
    void onFindNext();
    void onReplaceOne();
    void onReplaceAll();
    void onZoomChanged(int percent);
    void onCursorChanged();
    void onDocumentModified();
    void onOutlineItemClicked(QTreeWidgetItem *item, int column);
    void onAiProofread();
    void onAiWriteTemplate();
    void onAiTranslateRoEn();
    void onAiTranslateEnRo();
    void onAiSummarize();
    void refreshAiModelStatus();

private:
    void buildUi();
    void buildTopBar(QWidget *parent);
    void buildFormatToolbar(QWidget *parent);
    void buildFindBar(QWidget *parent);
    void buildOutlinePanel(QWidget *parent);
    void buildAiPanel(QWidget *parent);
    void buildStatusBar(QWidget *parent);
    void connectShortcuts();
    void updateWindowTitle();
    void retranslateUi();
    void refreshOutline();
    void refreshStats();
    void updateToolbarState();
    bool maybeSaveChanges();
    void setActiveColor(const QColor &c);
    void setActiveHighlight(const QColor &c);

    SpellChecker m_checker;
    DocumentMeta m_meta;
    QString m_currentPath;
    bool m_isModified = false;
    bool m_focusMode = false;
    bool m_updatingToolbar = false;
    int m_lastZoom = 100;

    // Layout chrome
    QWidget *m_topBar = nullptr;
    QWidget *m_formatBar = nullptr;
    QWidget *m_findBar = nullptr;
    QWidget *m_outlinePanel = nullptr;
    QWidget *m_aiPanel = nullptr;
    QWidget *m_statusStrip = nullptr;
    QSplitter *m_splitter = nullptr;
    QScrollArea *m_scrollArea = nullptr;
    PageCanvasHost *m_canvasHost = nullptr;

    // Top bar widgets
    QLabel *m_appBadge = nullptr;
    QToolButton *m_btnNew = nullptr;
    QToolButton *m_btnOpen = nullptr;
    QToolButton *m_btnSave = nullptr;
    QToolButton *m_btnPdf = nullptr;
    QToolButton *m_btnPrint = nullptr;
    QToolButton *m_btnUndo = nullptr;
    QToolButton *m_btnRedo = nullptr;
    QToolButton *m_btnOutline = nullptr;
    QToolButton *m_btnPaper = nullptr;
    QToolButton *m_btnFocus = nullptr;
    QToolButton *m_btnAi = nullptr;
    QPushButton *m_btnLang = nullptr;

    // Format bar widgets
    QComboBox *m_styleCombo = nullptr;
    QFontComboBox *m_fontCombo = nullptr;
    QComboBox *m_sizeCombo = nullptr;
    QToolButton *m_btnBold = nullptr;
    QToolButton *m_btnItalic = nullptr;
    QToolButton *m_btnUnderline = nullptr;
    QToolButton *m_btnStrike = nullptr;
    QToolButton *m_btnTextColor = nullptr;
    QToolButton *m_btnHighlight = nullptr;
    QToolButton *m_btnAlignLeft = nullptr;
    QToolButton *m_btnAlignCenter = nullptr;
    QToolButton *m_btnAlignRight = nullptr;
    QToolButton *m_btnAlignJustify = nullptr;
    QComboBox *m_spacingCombo = nullptr;
    QToolButton *m_btnBullet = nullptr;
    QToolButton *m_btnNumbered = nullptr;
    QToolButton *m_btnTable = nullptr;
    QToolButton *m_btnImage = nullptr;
    QToolButton *m_btnHeaderFooter = nullptr;
    QToolButton *m_btnFind = nullptr;
    QComboBox *m_zoomCombo = nullptr;

    // Find bar widgets
    QLineEdit *m_findEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QPushButton *m_findNextBtn = nullptr;
    QPushButton *m_replaceBtn = nullptr;
    QPushButton *m_replaceAllBtn = nullptr;
    QToolButton *m_findCloseBtn = nullptr;

    // Outline panel
    QLabel *m_outlineTitle = nullptr;
    QLabel *m_outlineEmpty = nullptr;
    QTreeWidget *m_outlineTree = nullptr;

    // AI panel
    QLabel *m_aiTitle = nullptr;
    QLabel *m_aiBadge = nullptr;
    QLabel *m_aiEngineLabel = nullptr;
    QLabel *m_aiSpellLabel = nullptr;
    QPushButton *m_aiProofreadBtn = nullptr;
    QPushButton *m_aiWriteBtn = nullptr;
    QPushButton *m_aiTransRoEnBtn = nullptr;
    QPushButton *m_aiTransEnRoBtn = nullptr;
    QPushButton *m_aiSummarizeBtn = nullptr;
    QLabel *m_aiHintLabel = nullptr;
    QLabel *m_aiResultLabel = nullptr;

    // Status bar
    QLabel *m_stWords = nullptr;
    QLabel *m_stChars = nullptr;
    QLabel *m_stParas = nullptr;
    QLabel *m_stPages = nullptr;
    QLabel *m_stReadTime = nullptr;
    QLabel *m_stSpell = nullptr;
    QLabel *m_stLang = nullptr;

    QTimer *m_statsTimer = nullptr;
    QColor m_currentTextColor = QColor(QStringLiteral("#1A202C"));
    QColor m_currentHighlightColor = QColor(QStringLiteral("#FEF08A"));
    bool m_outlineBeforeFocus = true;
    bool m_aiBeforeFocus = true;
};

} // namespace omaword
