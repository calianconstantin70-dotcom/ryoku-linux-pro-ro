#include "mainwindow.hpp"
#include "doc_dialogs.hpp"
#include "doc_io.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDate>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextList>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>
#include <QFutureWatcher>

namespace omaword {

namespace {
QFrame *makeVSep(QWidget *parent) {
    auto *f = new QFrame(parent);
    f->setObjectName(QStringLiteral("vSep"));
    f->setFrameShape(QFrame::NoFrame);
    return f;
}

QFrame *makeHSep(QWidget *parent) {
    auto *f = new QFrame(parent);
    f->setObjectName(QStringLiteral("hSep"));
    f->setFrameShape(QFrame::NoFrame);
    return f;
}

QToolButton *makeToolBtn(QWidget *parent, const QString &iconName, bool checkable = false) {
    auto *b = new QToolButton(parent);
    b->setIcon(makeSvgIcon(iconName, QStringLiteral("#C5CFDD"), 15));
    b->setIconSize(QSize(15, 15));
    b->setCheckable(checkable);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent) {
    resize(1380, 880);
    setMinimumSize(940, 600);
    setStyleSheet(omaWordStyleSheet());
    setWindowIcon(makeSvgIcon(QStringLiteral("logo"), QStringLiteral("#4F8CFF"), 32));

    buildUi();
    connectShortcuts();
    retranslateUi();

    m_statsTimer = new QTimer(this);
    m_statsTimer->setSingleShot(true);
    m_statsTimer->setInterval(120);
    connect(m_statsTimer, &QTimer::timeout, this, [this]() {
        refreshOutline();
        refreshStats();
    });

    // Detect local omarchy models asynchronously after startup so first frame is instant (<100ms)
    QTimer::singleShot(300, this, &MainWindow::refreshAiModelStatus);

    updateWindowTitle();
    refreshOutline();
    refreshStats();
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *rootLay = new QVBoxLayout(central);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);

    buildTopBar(central);
    buildFormatToolbar(central);
    buildFindBar(central);

    rootLay->addWidget(m_topBar);
    rootLay->addWidget(m_formatBar);
    rootLay->addWidget(m_findBar);
    m_findBar->setVisible(false);

    m_splitter = new QSplitter(Qt::Horizontal, central);
    m_splitter->setHandleWidth(1);
    m_splitter->setChildrenCollapsible(false);

    buildOutlinePanel(m_splitter);

    m_scrollArea = new QScrollArea(m_splitter);
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_canvasHost = new PageCanvasHost(&m_checker, m_scrollArea);
    m_scrollArea->setWidget(m_canvasHost);

    buildAiPanel(m_splitter);

    m_splitter->addWidget(m_outlinePanel);
    m_splitter->addWidget(m_scrollArea);
    m_splitter->addWidget(m_aiPanel);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setStretchFactor(2, 0);
    m_splitter->setSizes({212, 874, 286});

    rootLay->addWidget(m_splitter, 1);

    buildStatusBar(central);
    rootLay->addWidget(m_statusStrip);

    setCentralWidget(central);

    // Connect editor signals
    PageCanvas *ed = m_canvasHost->editor();
    connect(ed, &QTextEdit::textChanged, this, &MainWindow::onDocumentModified);
    connect(ed, &QTextEdit::cursorPositionChanged, this, &MainWindow::onCursorChanged);
    connect(ed, &QTextEdit::undoAvailable, m_btnUndo, &QWidget::setEnabled);
    connect(ed, &QTextEdit::redoAvailable, m_btnRedo, &QWidget::setEnabled);
    connect(ed, &PageCanvas::fileDropped, this, [this](const QString &path) {
        if (maybeSaveChanges()) openFile(path);
    });
    connect(ed, &PageCanvas::spellDictionaryUpdated, this, &MainWindow::refreshStats);
    connect(ed, &PageCanvas::imageResizeRequested, this, &MainWindow::onInsertOrResizeImage);
    m_btnUndo->setEnabled(false);
    m_btnRedo->setEnabled(false);
}

void MainWindow::buildTopBar(QWidget *parent) {
    m_topBar = new QWidget(parent);
    m_topBar->setObjectName(QStringLiteral("topStudioBar"));
    auto *lay = new QHBoxLayout(m_topBar);
    lay->setContentsMargins(10, 0, 10, 0);
    lay->setSpacing(4);

    auto *logoLbl = new QLabel(m_topBar);
    logoLbl->setPixmap(makeSvgIcon(QStringLiteral("logo"), QStringLiteral("#4F8CFF"), 18).pixmap(18, 18));
    lay->addWidget(logoLbl);

    m_appBadge = new QLabel(QStringLiteral("OmaWord"), m_topBar);
    m_appBadge->setObjectName(QStringLiteral("appBadge"));
    lay->addWidget(m_appBadge);
    lay->addSpacing(4);
    lay->addWidget(makeVSep(m_topBar));

    m_btnNew = makeToolBtn(m_topBar, QStringLiteral("new"));
    m_btnOpen = makeToolBtn(m_topBar, QStringLiteral("open"));
    m_btnSave = makeToolBtn(m_topBar, QStringLiteral("save"));
    m_btnPdf = makeToolBtn(m_topBar, QStringLiteral("pdf"));
    m_btnPdf->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_btnPrint = makeToolBtn(m_topBar, QStringLiteral("print"));

    connect(m_btnNew, &QToolButton::clicked, this, &MainWindow::onNewDocument);
    connect(m_btnOpen, &QToolButton::clicked, this, &MainWindow::onOpenDocument);
    connect(m_btnSave, &QToolButton::clicked, this, &MainWindow::onSaveDocument);
    connect(m_btnPdf, &QToolButton::clicked, this, &MainWindow::onExportPdf);
    connect(m_btnPrint, &QToolButton::clicked, this, &MainWindow::onPrintDocument);

    lay->addWidget(m_btnNew);
    lay->addWidget(m_btnOpen);
    lay->addWidget(m_btnSave);
    lay->addWidget(m_btnPdf);
    lay->addWidget(m_btnPrint);
    lay->addWidget(makeVSep(m_topBar));

    m_btnUndo = makeToolBtn(m_topBar, QStringLiteral("undo"));
    m_btnRedo = makeToolBtn(m_topBar, QStringLiteral("redo"));
    connect(m_btnUndo, &QToolButton::clicked, this, [this]() { canvas()->undo(); });
    connect(m_btnRedo, &QToolButton::clicked, this, [this]() { canvas()->redo(); });
    lay->addWidget(m_btnUndo);
    lay->addWidget(m_btnRedo);

    lay->addStretch();

    m_btnOutline = makeToolBtn(m_topBar, QStringLiteral("outline"), true);
    m_btnOutline->setChecked(true);
    m_btnOutline->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    m_btnPaper = makeToolBtn(m_topBar, QStringLiteral("moon"), true);
    m_btnPaper->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    m_btnFocus = makeToolBtn(m_topBar, QStringLiteral("focus"), true);
    m_btnFocus->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    m_btnAi = makeToolBtn(m_topBar, QStringLiteral("ai"), true);
    m_btnAi->setChecked(true);
    m_btnAi->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_btnAi->setIcon(makeSvgIcon(QStringLiteral("ai"), QStringLiteral("#4F8CFF"), 15));

    m_btnLang = new QPushButton(QStringLiteral("RO / EN"), m_topBar);
    m_btnLang->setObjectName(QStringLiteral("langBtn"));
    m_btnLang->setCursor(Qt::PointingHandCursor);

    connect(m_btnOutline, &QToolButton::clicked, this, &MainWindow::onToggleOutline);
    connect(m_btnPaper, &QToolButton::clicked, this, &MainWindow::onTogglePaperTheme);
    connect(m_btnFocus, &QToolButton::clicked, this, &MainWindow::onToggleFocusMode);
    connect(m_btnAi, &QToolButton::clicked, this, &MainWindow::onToggleAiPanel);
    connect(m_btnLang, &QPushButton::clicked, this, &MainWindow::onToggleLanguage);

    lay->addWidget(m_btnOutline);
    lay->addWidget(m_btnPaper);
    lay->addWidget(m_btnFocus);
    lay->addWidget(m_btnAi);
    lay->addWidget(makeVSep(m_topBar));
    lay->addWidget(m_btnLang);
}

void MainWindow::buildFormatToolbar(QWidget *parent) {
    m_formatBar = new QWidget(parent);
    m_formatBar->setObjectName(QStringLiteral("formatToolbar"));
    auto *lay = new QHBoxLayout(m_formatBar);
    lay->setContentsMargins(10, 4, 10, 4);
    lay->setSpacing(4);

    m_styleCombo = new QComboBox(m_formatBar);
    m_styleCombo->setMinimumWidth(104);
    connect(m_styleCombo, qOverload<int>(&QComboBox::activated), this, &MainWindow::onStyleChanged);
    lay->addWidget(m_styleCombo);

    m_fontCombo = new QFontComboBox(m_formatBar);
    m_fontCombo->setMaximumWidth(148);
    m_fontCombo->setCurrentFont(QFont(QStringLiteral("Inter")));
    connect(m_fontCombo, &QFontComboBox::currentFontChanged, this, &MainWindow::onFontFamilyChanged);
    lay->addWidget(m_fontCombo);

    m_sizeCombo = new QComboBox(m_formatBar);
    m_sizeCombo->setEditable(true);
    m_sizeCombo->setMaximumWidth(58);
    for (int sz : {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 26, 32, 40}) {
        m_sizeCombo->addItem(QString::number(sz));
    }
    m_sizeCombo->setCurrentText(QStringLiteral("11"));
    connect(m_sizeCombo, &QComboBox::currentTextChanged, this, &MainWindow::onFontSizeChanged);
    lay->addWidget(m_sizeCombo);

    lay->addWidget(makeVSep(m_formatBar));

    m_btnBold = new QToolButton(m_formatBar);
    m_btnBold->setText(QStringLiteral("B"));
    m_btnBold->setCheckable(true);
    m_btnBold->setFixedWidth(24);
    m_btnBold->setStyleSheet(QStringLiteral("font-weight:800;"));
    connect(m_btnBold, &QToolButton::toggled, this, [this](bool on) {
        if (m_updatingToolbar) return;
        QTextCharFormat fmt;
        fmt.setFontWeight(on ? QFont::Bold : QFont::Normal);
        canvas()->mergeCurrentCharFormat(fmt);
        canvas()->setFocus();
    });

    m_btnItalic = new QToolButton(m_formatBar);
    m_btnItalic->setText(QStringLiteral("I"));
    m_btnItalic->setCheckable(true);
    m_btnItalic->setFixedWidth(24);
    m_btnItalic->setStyleSheet(QStringLiteral("font-style:italic; font-weight:600;"));
    connect(m_btnItalic, &QToolButton::toggled, this, [this](bool on) {
        if (m_updatingToolbar) return;
        QTextCharFormat fmt;
        fmt.setFontItalic(on);
        canvas()->mergeCurrentCharFormat(fmt);
        canvas()->setFocus();
    });

    m_btnUnderline = new QToolButton(m_formatBar);
    m_btnUnderline->setText(QStringLiteral("U"));
    m_btnUnderline->setCheckable(true);
    m_btnUnderline->setFixedWidth(24);
    m_btnUnderline->setStyleSheet(QStringLiteral("text-decoration:underline;"));
    connect(m_btnUnderline, &QToolButton::toggled, this, [this](bool on) {
        if (m_updatingToolbar) return;
        QTextCharFormat fmt;
        fmt.setFontUnderline(on);
        canvas()->mergeCurrentCharFormat(fmt);
        canvas()->setFocus();
    });

    m_btnStrike = new QToolButton(m_formatBar);
    m_btnStrike->setText(QStringLiteral("S"));
    m_btnStrike->setCheckable(true);
    m_btnStrike->setFixedWidth(24);
    m_btnStrike->setStyleSheet(QStringLiteral("text-decoration:line-through;"));
    connect(m_btnStrike, &QToolButton::toggled, this, [this](bool on) {
        if (m_updatingToolbar) return;
        QTextCharFormat fmt;
        fmt.setFontStrikeOut(on);
        canvas()->mergeCurrentCharFormat(fmt);
        canvas()->setFocus();
    });

    m_btnTextColor = new QToolButton(m_formatBar);
    m_btnTextColor->setText(QStringLiteral("A"));
    m_btnTextColor->setFixedWidth(26);
    m_btnTextColor->setStyleSheet(QStringLiteral("font-weight:700; border-bottom: 2px solid #4F8CFF;"));
    connect(m_btnTextColor, &QToolButton::clicked, this, &MainWindow::onTextColor);

    m_btnHighlight = new QToolButton(m_formatBar);
    m_btnHighlight->setText(QStringLiteral("H"));
    m_btnHighlight->setFixedWidth(26);
    m_btnHighlight->setStyleSheet(QStringLiteral("font-weight:700; border-bottom: 2px solid #F59E0B;"));
    connect(m_btnHighlight, &QToolButton::clicked, this, &MainWindow::onHighlightColor);

    lay->addWidget(m_btnBold);
    lay->addWidget(m_btnItalic);
    lay->addWidget(m_btnUnderline);
    lay->addWidget(m_btnStrike);
    lay->addWidget(m_btnTextColor);
    lay->addWidget(m_btnHighlight);

    lay->addWidget(makeVSep(m_formatBar));

    m_btnAlignLeft = makeToolBtn(m_formatBar, QStringLiteral("align_left"), true);
    m_btnAlignCenter = makeToolBtn(m_formatBar, QStringLiteral("align_center"), true);
    m_btnAlignRight = makeToolBtn(m_formatBar, QStringLiteral("align_right"), true);
    m_btnAlignJustify = makeToolBtn(m_formatBar, QStringLiteral("align_justify"), true);
    connect(m_btnAlignLeft, &QToolButton::clicked, this, [this]() { onAlignment(Qt::AlignLeft); });
    connect(m_btnAlignCenter, &QToolButton::clicked, this, [this]() { onAlignment(Qt::AlignCenter); });
    connect(m_btnAlignRight, &QToolButton::clicked, this, [this]() { onAlignment(Qt::AlignRight); });
    connect(m_btnAlignJustify, &QToolButton::clicked, this, [this]() { onAlignment(Qt::AlignJustify); });

    lay->addWidget(m_btnAlignLeft);
    lay->addWidget(m_btnAlignCenter);
    lay->addWidget(m_btnAlignRight);
    lay->addWidget(m_btnAlignJustify);

    m_spacingCombo = new QComboBox(m_formatBar);
    m_spacingCombo->setMaximumWidth(64);
    m_spacingCombo->addItem(QStringLiteral("1.0"), 100);
    m_spacingCombo->addItem(QStringLiteral("1.15"), 115);
    m_spacingCombo->addItem(QStringLiteral("1.5"), 150);
    m_spacingCombo->addItem(QStringLiteral("2.0"), 200);
    m_spacingCombo->setCurrentIndex(1);
    connect(m_spacingCombo, qOverload<int>(&QComboBox::activated), this, &MainWindow::onLineSpacingChanged);
    lay->addWidget(m_spacingCombo);

    m_btnBullet = makeToolBtn(m_formatBar, QStringLiteral("list_bullet"), true);
    m_btnNumbered = makeToolBtn(m_formatBar, QStringLiteral("list_num"), true);
    connect(m_btnBullet, &QToolButton::clicked, this, &MainWindow::onToggleBulletList);
    connect(m_btnNumbered, &QToolButton::clicked, this, &MainWindow::onToggleNumberedList);
    lay->addWidget(m_btnBullet);
    lay->addWidget(m_btnNumbered);

    lay->addWidget(makeVSep(m_formatBar));

    m_btnTable = makeToolBtn(m_formatBar, QStringLiteral("table"));
    m_btnImage = makeToolBtn(m_formatBar, QStringLiteral("image"));
    m_btnHeaderFooter = makeToolBtn(m_formatBar, QStringLiteral("header_footer"));
    m_btnFind = makeToolBtn(m_formatBar, QStringLiteral("find"), true);

    connect(m_btnTable, &QToolButton::clicked, this, &MainWindow::onInsertTable);
    connect(m_btnImage, &QToolButton::clicked, this, &MainWindow::onInsertOrResizeImage);
    connect(m_btnHeaderFooter, &QToolButton::clicked, this, &MainWindow::onEditHeaderFooter);
    connect(m_btnFind, &QToolButton::clicked, this, &MainWindow::onToggleFindBar);

    lay->addWidget(m_btnTable);
    lay->addWidget(m_btnImage);
    lay->addWidget(m_btnHeaderFooter);
    lay->addWidget(m_btnFind);

    lay->addStretch();

    m_zoomCombo = new QComboBox(m_formatBar);
    m_zoomCombo->setMaximumWidth(74);
    for (int z : {50, 75, 90, 100, 115, 125, 150, 175, 200, 250}) {
        m_zoomCombo->addItem(QStringLiteral("%1%").arg(z), z);
    }
    m_zoomCombo->setCurrentText(QStringLiteral("100%"));
    connect(m_zoomCombo, qOverload<int>(&QComboBox::activated), this, [this](int idx) {
        onZoomChanged(m_zoomCombo->itemData(idx).toInt());
    });
    lay->addWidget(m_zoomCombo);
}

void MainWindow::buildFindBar(QWidget *parent) {
    m_findBar = new QWidget(parent);
    m_findBar->setObjectName(QStringLiteral("findBar"));
    auto *lay = new QHBoxLayout(m_findBar);
    lay->setContentsMargins(10, 4, 10, 4);
    lay->setSpacing(6);

    m_findEdit = new QLineEdit(m_findBar);
    m_findEdit->setMaximumWidth(220);
    m_replaceEdit = new QLineEdit(m_findBar);
    m_replaceEdit->setMaximumWidth(220);
    m_findNextBtn = new QPushButton(m_findBar);
    m_replaceBtn = new QPushButton(m_findBar);
    m_replaceAllBtn = new QPushButton(m_findBar);
    m_findCloseBtn = new QToolButton(m_findBar);
    m_findCloseBtn->setText(QStringLiteral("✕"));

    connect(m_findEdit, &QLineEdit::returnPressed, this, &MainWindow::onFindNext);
    connect(m_findNextBtn, &QPushButton::clicked, this, &MainWindow::onFindNext);
    connect(m_replaceBtn, &QPushButton::clicked, this, &MainWindow::onReplaceOne);
    connect(m_replaceAllBtn, &QPushButton::clicked, this, &MainWindow::onReplaceAll);
    connect(m_findCloseBtn, &QToolButton::clicked, this, [this]() {
        m_findBar->setVisible(false);
        m_btnFind->setChecked(false);
        canvas()->setFocus();
    });

    lay->addWidget(m_findEdit);
    lay->addWidget(m_findNextBtn);
    lay->addWidget(m_replaceEdit);
    lay->addWidget(m_replaceBtn);
    lay->addWidget(m_replaceAllBtn);
    lay->addStretch();
    lay->addWidget(m_findCloseBtn);
}

void MainWindow::buildOutlinePanel(QWidget *parent) {
    m_outlinePanel = new QWidget(parent);
    m_outlinePanel->setObjectName(QStringLiteral("outlinePanel"));
    m_outlinePanel->setMinimumWidth(170);
    m_outlinePanel->setMaximumWidth(320);

    auto *lay = new QVBoxLayout(m_outlinePanel);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(6);

    m_outlineTitle = new QLabel(m_outlinePanel);
    m_outlineTitle->setObjectName(QStringLiteral("panelTitle"));
    lay->addWidget(m_outlineTitle);
    lay->addWidget(makeHSep(m_outlinePanel));

    m_outlineTree = new QTreeWidget(m_outlinePanel);
    m_outlineTree->setHeaderHidden(true);
    m_outlineTree->setIndentation(12);
    m_outlineTree->setRootIsDecorated(false);
    connect(m_outlineTree, &QTreeWidget::itemClicked, this, &MainWindow::onOutlineItemClicked);
    lay->addWidget(m_outlineTree, 1);

    m_outlineEmpty = new QLabel(m_outlinePanel);
    m_outlineEmpty->setObjectName(QStringLiteral("mutedLabel"));
    m_outlineEmpty->setWordWrap(true);
    m_outlineEmpty->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    lay->addWidget(m_outlineEmpty);
}

void MainWindow::buildAiPanel(QWidget *parent) {
    m_aiPanel = new QWidget(parent);
    m_aiPanel->setObjectName(QStringLiteral("aiStudioPanel"));
    m_aiPanel->setMinimumWidth(260);
    m_aiPanel->setMaximumWidth(360);

    auto *lay = new QVBoxLayout(m_aiPanel);
    lay->setContentsMargins(12, 10, 12, 12);
    lay->setSpacing(8);

    m_aiTitle = new QLabel(m_aiPanel);
    m_aiTitle->setObjectName(QStringLiteral("panelTitle"));
    lay->addWidget(m_aiTitle);

    m_aiBadge = new QLabel(m_aiPanel);
    m_aiBadge->setObjectName(QStringLiteral("offlineBadge"));
    m_aiBadge->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lay->addWidget(m_aiBadge);

    m_aiEngineLabel = new QLabel(m_aiPanel);
    m_aiEngineLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_aiEngineLabel->setWordWrap(true);
    lay->addWidget(m_aiEngineLabel);

    lay->addWidget(makeHSep(m_aiPanel));

    m_aiProofreadBtn = new QPushButton(m_aiPanel);
    m_aiProofreadBtn->setObjectName(QStringLiteral("aiActionCard"));
    m_aiWriteBtn = new QPushButton(m_aiPanel);
    m_aiWriteBtn->setObjectName(QStringLiteral("aiActionCard"));
    m_aiTransRoEnBtn = new QPushButton(m_aiPanel);
    m_aiTransRoEnBtn->setObjectName(QStringLiteral("aiActionCard"));
    m_aiTransEnRoBtn = new QPushButton(m_aiPanel);
    m_aiTransEnRoBtn->setObjectName(QStringLiteral("aiActionCard"));
    m_aiSummarizeBtn = new QPushButton(m_aiPanel);
    m_aiSummarizeBtn->setObjectName(QStringLiteral("aiActionCard"));

    for (QPushButton *b : {m_aiProofreadBtn, m_aiWriteBtn, m_aiTransRoEnBtn, m_aiTransEnRoBtn, m_aiSummarizeBtn}) {
        b->setCursor(Qt::PointingHandCursor);
        lay->addWidget(b);
    }

    connect(m_aiProofreadBtn, &QPushButton::clicked, this, &MainWindow::onAiProofread);
    connect(m_aiWriteBtn, &QPushButton::clicked, this, &MainWindow::onAiWriteTemplate);
    connect(m_aiTransRoEnBtn, &QPushButton::clicked, this, &MainWindow::onAiTranslateRoEn);
    connect(m_aiTransEnRoBtn, &QPushButton::clicked, this, &MainWindow::onAiTranslateEnRo);
    connect(m_aiSummarizeBtn, &QPushButton::clicked, this, &MainWindow::onAiSummarize);

    lay->addWidget(makeHSep(m_aiPanel));

    m_aiSpellLabel = new QLabel(m_aiPanel);
    m_aiSpellLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_aiSpellLabel->setWordWrap(true);
    lay->addWidget(m_aiSpellLabel);

    m_aiResultLabel = new QLabel(m_aiPanel);
    m_aiResultLabel->setWordWrap(true);
    m_aiResultLabel->setStyleSheet(QStringLiteral("color:#C5CFDD; background:#161C26; border:1px solid #222B38; border-radius:4px; padding:8px; font-size:11px;"));
    m_aiResultLabel->setVisible(false);
    lay->addWidget(m_aiResultLabel);

    lay->addStretch();

    m_aiHintLabel = new QLabel(m_aiPanel);
    m_aiHintLabel->setObjectName(QStringLiteral("mutedLabel"));
    m_aiHintLabel->setWordWrap(true);
    lay->addWidget(m_aiHintLabel);
}

void MainWindow::buildStatusBar(QWidget *parent) {
    m_statusStrip = new QWidget(parent);
    m_statusStrip->setObjectName(QStringLiteral("statusStrip"));
    auto *lay = new QHBoxLayout(m_statusStrip);
    lay->setContentsMargins(10, 0, 10, 0);
    lay->setSpacing(6);

    auto mk = [this]() {
        auto *l = new QLabel(m_statusStrip);
        l->setObjectName(QStringLiteral("statusPill"));
        return l;
    };

    m_stWords = mk();
    m_stChars = mk();
    m_stParas = mk();
    m_stPages = mk();
    m_stReadTime = mk();
    m_stSpell = mk();
    m_stLang = mk();
    m_stLang->setStyleSheet(QStringLiteral("color:#4F8CFF; font-weight:700; font-size:11px; padding:0 6px;"));

    lay->addWidget(m_stWords);
    lay->addWidget(makeVSep(m_statusStrip));
    lay->addWidget(m_stChars);
    lay->addWidget(makeVSep(m_statusStrip));
    lay->addWidget(m_stParas);
    lay->addWidget(makeVSep(m_statusStrip));
    lay->addWidget(m_stPages);
    lay->addWidget(makeVSep(m_statusStrip));
    lay->addWidget(m_stReadTime);
    lay->addStretch();
    lay->addWidget(m_stSpell);
    lay->addWidget(makeVSep(m_statusStrip));
    lay->addWidget(m_stLang);
}

void MainWindow::connectShortcuts() {
    connect(new QShortcut(QKeySequence::New, this), &QShortcut::activated, this, &MainWindow::onNewDocument);
    connect(new QShortcut(QKeySequence::Open, this), &QShortcut::activated, this, &MainWindow::onOpenDocument);
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, &MainWindow::onSaveDocument);
    connect(new QShortcut(QKeySequence::SaveAs, this), &QShortcut::activated, this, &MainWindow::onSaveAsDocument);
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, &MainWindow::onToggleFindBar);
    connect(new QShortcut(QKeySequence::Print, this), &QShortcut::activated, this, &MainWindow::onPrintDocument);
    connect(new QShortcut(QKeySequence(Qt::Key_F11), this), &QShortcut::activated, this, &MainWindow::onToggleFocusMode);
    connect(new QShortcut(QKeySequence::Bold, this), &QShortcut::activated, this, [this]() { m_btnBold->toggle(); });
    connect(new QShortcut(QKeySequence::Italic, this), &QShortcut::activated, this, [this]() { m_btnItalic->toggle(); });
    connect(new QShortcut(QKeySequence::Underline, this), &QShortcut::activated, this, [this]() { m_btnUnderline->toggle(); });
}

void MainWindow::retranslateUi() {
    // Top bar
    m_btnNew->setToolTip(i18n("Document nou (Ctrl+N)", "New document (Ctrl+N)"));
    m_btnOpen->setToolTip(i18n("Deschide document (Ctrl+O)", "Open document (Ctrl+O)"));
    m_btnSave->setToolTip(i18n("Salvează (Ctrl+S)", "Save (Ctrl+S)"));
    m_btnPdf->setText(i18n("Export PDF", "Export PDF"));
    m_btnPdf->setToolTip(i18n("Exportă ca PDF A4 cu antet, subsol și numerotare pagini", "Export A4 PDF with header, footer, and page numbers"));
    m_btnPrint->setToolTip(i18n("Tipărește (Ctrl+P)", "Print (Ctrl+P)"));
    m_btnUndo->setToolTip(i18n("Anulează (Ctrl+Z)", "Undo (Ctrl+Z)"));
    m_btnRedo->setToolTip(i18n("Reface (Ctrl+Y)", "Redo (Ctrl+Y)"));

    m_btnOutline->setText(i18n("Cuprins", "Outline"));
    const bool darkPaper = (m_canvasHost->editor()->paperTheme() == PaperTheme::DarkStudio);
    m_btnPaper->setText(darkPaper ? i18n("Hârtie Dark", "Dark Paper") : i18n("Hârtie Albă", "Light Paper"));
    m_btnPaper->setIcon(makeSvgIcon(darkPaper ? QStringLiteral("moon") : QStringLiteral("paper"), QStringLiteral("#C5CFDD"), 15));
    m_btnFocus->setText(i18n("Concentrare", "Focus"));
    m_btnFocus->setToolTip(i18n("Mod Concentrare fără distrageri (F11)", "Distraction-free Focus Mode (F11)"));
    m_btnAi->setText(i18n("AI Studio", "AI Studio"));
    m_btnLang->setText(currentLang() == Lang::RO ? QStringLiteral("RO  |  en") : QStringLiteral("ro  |  EN"));
    m_btnLang->setToolTip(i18n("Comută limba interfeței RO / EN", "Switch UI language RO / EN"));

    // Styles combo
    const int curStyle = m_styleCombo->currentIndex();
    m_styleCombo->clear();
    m_styleCombo->addItem(i18n("Normal", "Normal"), static_cast<int>(ParagraphStyle::Normal));
    m_styleCombo->addItem(i18n("Titlu 1", "Heading 1"), static_cast<int>(ParagraphStyle::Heading1));
    m_styleCombo->addItem(i18n("Titlu 2", "Heading 2"), static_cast<int>(ParagraphStyle::Heading2));
    m_styleCombo->addItem(i18n("Titlu 3", "Heading 3"), static_cast<int>(ParagraphStyle::Heading3));
    m_styleCombo->addItem(i18n("Citat", "Quote"), static_cast<int>(ParagraphStyle::Quote));
    m_styleCombo->addItem(i18n("Cod", "Code"), static_cast<int>(ParagraphStyle::Code));
    m_styleCombo->setCurrentIndex(curStyle >= 0 ? curStyle : 0);

    // Format bar tooltips
    m_btnBold->setToolTip(i18n("Aldin (Ctrl+B)", "Bold (Ctrl+B)"));
    m_btnItalic->setToolTip(i18n("Cursiv (Ctrl+I)", "Italic (Ctrl+I)"));
    m_btnUnderline->setToolTip(i18n("Subliniat (Ctrl+U)", "Underline (Ctrl+U)"));
    m_btnStrike->setToolTip(i18n("Tăiat", "Strikethrough"));
    m_btnTextColor->setToolTip(i18n("Culoare text", "Text color"));
    m_btnHighlight->setToolTip(i18n("Evidențiere text", "Highlight color"));
    m_btnAlignLeft->setToolTip(i18n("Aliniere stânga", "Align left"));
    m_btnAlignCenter->setToolTip(i18n("Centrare", "Align center"));
    m_btnAlignRight->setToolTip(i18n("Aliniere dreapta", "Align right"));
    m_btnAlignJustify->setToolTip(i18n("Aliniere stânga-dreapta", "Justify"));
    m_spacingCombo->setToolTip(i18n("Spațiere rânduri", "Line spacing"));
    m_btnBullet->setToolTip(i18n("Listă cu marcatori", "Bullet list"));
    m_btnNumbered->setToolTip(i18n("Listă numerotată", "Numbered list"));
    m_btnTable->setToolTip(i18n("Inserează tabel", "Insert table"));
    m_btnImage->setToolTip(i18n("Inserează sau redimensionează imagine", "Insert or resize image"));
    m_btnHeaderFooter->setToolTip(i18n("Antet și subsol (numerotare pagini)", "Header & Footer (page numbering)"));
    m_btnFind->setToolTip(i18n("Găsește și înlocuiește (Ctrl+F)", "Find & Replace (Ctrl+F)"));
    m_zoomCombo->setToolTip(i18n("Nivel zoom (50%–250%)", "Zoom level (50%–250%)"));

    // Find bar
    m_findEdit->setPlaceholderText(i18n("Găsește în document...", "Find in document..."));
    m_replaceEdit->setPlaceholderText(i18n("Înlocuiește cu...", "Replace with..."));
    m_findNextBtn->setText(i18n("Găsește", "Find"));
    m_replaceBtn->setText(i18n("Înlocuiește", "Replace"));
    m_replaceAllBtn->setText(i18n("Înlocuiește tot", "Replace All"));

    // Outline panel
    m_outlineTitle->setText(i18n("Cuprins", "Outline"));
    m_outlineEmpty->setText(i18n("Adaugă stiluri „Titlu 1 / 2 / 3” pentru navigare rapidă.",
                                 "Apply Heading 1 / 2 / 3 styles for quick navigation."));

    // AI Studio panel
    m_aiTitle->setText(i18n("AI Local Studio", "Local AI Studio"));
    m_aiBadge->setText(i18n("● 100% OFFLINE", "● 100% OFFLINE"));
    m_aiProofreadBtn->setText(i18n("✦ Corectează && îmbunătățește textul", "✦ Proofread && Improve Text"));
    m_aiWriteBtn->setText(i18n("✎ Scrie o scrisoare / cerere / articol", "✎ Write Letter / Request / Article"));
    m_aiTransRoEnBtn->setText(i18n("⇄ Tradu documentul RO → EN", "⇄ Translate Document RO → EN"));
    m_aiTransEnRoBtn->setText(i18n("⇄ Tradu documentul EN → RO", "⇄ Translate Document EN → RO"));
    m_aiSummarizeBtn->setText(i18n("≡ Rezumă documentul", "≡ Summarize Document"));
    m_aiSpellLabel->setText(i18n("Ortografie: %1", "Spellcheck: %1")
                                .arg(currentLang() == Lang::RO ? m_checker.engineStatusRo() : m_checker.engineStatusEn()));
    m_aiHintLabel->setText(i18n("Fără Ollama HTTP sau chei cloud. Toate algoritmele rulează instant local.",
                                "No Ollama HTTP or cloud API keys. All algorithms run locally and instantly."));

    m_canvasHost->refreshFrame();
    refreshAiModelStatus();
    refreshStats();
    updateWindowTitle();
}

void MainWindow::setLanguage(Lang lang) {
    setCurrentLang(lang);
    if (m_canvasHost && m_canvasHost->editor()->spellHighlighter()) {
        m_canvasHost->editor()->spellHighlighter()->setRomanianMode(lang == Lang::RO);
    }
    retranslateUi();
}

void MainWindow::onToggleLanguage() {
    setLanguage(currentLang() == Lang::RO ? Lang::EN : Lang::RO);
}

void MainWindow::setAiPanelVisible(bool visible) {
    m_aiPanel->setVisible(visible);
    m_btnAi->setChecked(visible);
}

void MainWindow::setOutlinePanelVisible(bool visible) {
    m_outlinePanel->setVisible(visible);
    m_btnOutline->setChecked(visible);
}

void MainWindow::refreshAiModelStatus() {
    auto *watcher = new QFutureWatcher<LocalAiModelStatus>(this);
    connect(watcher, &QFutureWatcher<LocalAiModelStatus>::finished, this, [this, watcher]() {
        const auto st = watcher->result();
        m_aiEngineLabel->setText(currentLang() == Lang::RO ? st.summaryRo : st.summaryEn);
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([]() {
        return detectLocalOmarchyModels();
    }));
}

void MainWindow::updateWindowTitle() {
    const QString name = m_currentPath.isEmpty()
        ? i18n("Document nou", "Untitled")
        : QFileInfo(m_currentPath).fileName();
    setWindowTitle(QStringLiteral("%1%2 — OmaWord").arg(m_isModified ? QStringLiteral("● ") : QString(), name));
}

bool MainWindow::maybeSaveChanges() {
    if (!m_isModified) return true;
    const auto ans = QMessageBox::question(
        this,
        i18n("Modificări nesalvate", "Unsaved changes"),
        i18n("Documentul curent are modificări nesalvate. Dorești să le salvezi?",
             "The current document has unsaved changes. Would you like to save them?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (ans == QMessageBox::Save) {
        return saveFile(m_currentPath);
    }
    return ans == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (maybeSaveChanges()) event->accept();
    else event->ignore();
}

void MainWindow::onNewDocument() {
    if (!maybeSaveChanges()) return;
    canvas()->clear();
    m_meta = DocumentMeta{};
    m_currentPath.clear();
    m_isModified = false;
    m_canvasHost->setDocumentMeta(m_meta);
    refreshOutline();
    refreshStats();
    updateWindowTitle();
}

void MainWindow::onOpenDocument() {
    if (!maybeSaveChanges()) return;
    const QString path = QFileDialog::getOpenFileName(
        this, i18n("Deschide document", "Open Document"), QString(), fileOpenFilter());
    if (path.isEmpty()) return;
    openFile(path);
}

bool MainWindow::openFile(const QString &path) {
    DocumentMeta loadedMeta;
    const IoResult res = loadDocumentFromFile(path, canvas()->document(), loadedMeta, canvas()->paperTheme());
    if (!res.ok) {
        QMessageBox::warning(this, i18n("Eroare la deschidere", "Open Error"), res.errorMessage);
        return false;
    }
    m_meta = loadedMeta;
    m_currentPath = path;
    m_isModified = false;
    m_canvasHost->setDocumentMeta(m_meta);
    if (auto *sh = canvas()->spellHighlighter()) {
        sh->setRomanianMode(m_checker.looksRomanian(canvas()->toPlainText()));
        sh->rehighlight();
    }
    refreshOutline();
    refreshStats();
    updateWindowTitle();
    return true;
}

void MainWindow::onSaveDocument() {
    saveFile(m_currentPath);
}

void MainWindow::onSaveAsDocument() {
    saveFile(QString());
}

bool MainWindow::saveFile(const QString &pathArg) {
    QString target = pathArg;
    if (target.isEmpty()) {
        target = QFileDialog::getSaveFileName(
            this, i18n("Salvează documentul", "Save Document"),
            m_meta.title.isEmpty() ? i18n("document.docx", "document.docx") : m_meta.title + QStringLiteral(".docx"),
            fileSaveFilter());
        if (target.isEmpty()) return false;
    }
    if (QFileInfo(target).suffix().isEmpty()) {
        target += QStringLiteral(".docx");
    }
    const IoResult res = saveDocumentToFile(target, canvas()->document(), m_meta);
    if (!res.ok) {
        QMessageBox::warning(this, i18n("Eroare la salvare", "Save Error"), res.errorMessage);
        return false;
    }
    if (detectFormatFromPath(target) != DocFormat::Pdf) {
        m_currentPath = target;
        m_meta.title = QFileInfo(target).completeBaseName();
        m_isModified = false;
        m_canvasHost->setDocumentMeta(m_meta);
        updateWindowTitle();
    }
    return true;
}

void MainWindow::onExportPdf() {
    const QString suggested = m_currentPath.isEmpty()
        ? i18n("document.pdf", "document.pdf")
        : QFileInfo(m_currentPath).completeBaseName() + QStringLiteral(".pdf");
    QString path = QFileDialog::getSaveFileName(
        this, i18n("Exportă ca PDF", "Export as PDF"), suggested, QStringLiteral("PDF (*.pdf)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) path += QStringLiteral(".pdf");

    const IoResult res = exportDocumentToPdf(path, canvas()->document(), m_meta);
    if (!res.ok) {
        QMessageBox::warning(this, i18n("Eroare export PDF", "PDF Export Error"), res.errorMessage);
        return;
    }
    m_aiResultLabel->setVisible(true);
    m_aiResultLabel->setText(i18n("PDF exportat cu succes: %1", "PDF exported successfully: %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onPrintDocument() {
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(i18n("Tipărește documentul", "Print Document"));
    if (dlg.exec() == QDialog::Accepted) {
        canvas()->print(&printer);
    }
}

void MainWindow::onToggleFocusMode() {
    m_focusMode = !m_focusMode;
    m_btnFocus->setChecked(m_focusMode);
    if (m_focusMode) {
        m_outlineBeforeFocus = m_outlinePanel->isVisible();
        m_aiBeforeFocus = m_aiPanel->isVisible();
        m_outlinePanel->setVisible(false);
        m_aiPanel->setVisible(false);
        m_formatBar->setVisible(false);
        m_statusStrip->setVisible(false);
        showFullScreen();
    } else {
        m_outlinePanel->setVisible(m_outlineBeforeFocus);
        m_aiPanel->setVisible(m_aiBeforeFocus);
        m_formatBar->setVisible(true);
        m_statusStrip->setVisible(true);
        showNormal();
    }
}

void MainWindow::onTogglePaperTheme() {
    const PaperTheme next = (canvas()->paperTheme() == PaperTheme::Light)
        ? PaperTheme::DarkStudio : PaperTheme::Light;
    m_canvasHost->setPaperTheme(next);
    m_btnPaper->setChecked(next == PaperTheme::DarkStudio);
    retranslateUi();
}

void MainWindow::onToggleOutline() {
    m_outlinePanel->setVisible(m_btnOutline->isChecked());
}

void MainWindow::onToggleAiPanel() {
    m_aiPanel->setVisible(m_btnAi->isChecked());
}

void MainWindow::onStyleChanged(int index) {
    if (m_updatingToolbar || index < 0) return;
    const auto st = static_cast<ParagraphStyle>(m_styleCombo->itemData(index).toInt());
    QTextCursor cur = canvas()->textCursor();
    applyParagraphStyle(cur, st, canvas()->paperTheme());
    canvas()->setTextCursor(cur);
    canvas()->setFocus();
    refreshOutline();
}

void MainWindow::onFontFamilyChanged(const QFont &f) {
    if (m_updatingToolbar) return;
    QTextCharFormat fmt;
    fmt.setFontFamilies({f.family()});
    canvas()->mergeCurrentCharFormat(fmt);
}

void MainWindow::onFontSizeChanged(const QString &text) {
    if (m_updatingToolbar) return;
    bool ok = false;
    const double sz = text.toDouble(&ok);
    if (!ok || sz < 6.0 || sz > 120.0) return;
    QTextCharFormat fmt;
    fmt.setFontPointSize(sz);
    canvas()->mergeCurrentCharFormat(fmt);
}

void MainWindow::onTextColor() {
    const QColor c = QColorDialog::getColor(m_currentTextColor, this, i18n("Culoare text", "Text Color"));
    if (!c.isValid()) return;
    m_currentTextColor = c;
    setActiveColor(c);
}

void MainWindow::setActiveColor(const QColor &c) {
    QTextCharFormat fmt;
    fmt.setForeground(c);
    canvas()->mergeCurrentCharFormat(fmt);
    m_btnTextColor->setStyleSheet(QStringLiteral("font-weight:700; border-bottom: 2px solid %1;").arg(c.name()));
    canvas()->setFocus();
}

void MainWindow::onHighlightColor() {
    const QColor c = QColorDialog::getColor(m_currentHighlightColor, this, i18n("Evidențiere text", "Highlight Color"));
    if (!c.isValid()) return;
    m_currentHighlightColor = c;
    setActiveHighlight(c);
}

void MainWindow::setActiveHighlight(const QColor &c) {
    QTextCharFormat fmt;
    fmt.setBackground(c);
    canvas()->mergeCurrentCharFormat(fmt);
    m_btnHighlight->setStyleSheet(QStringLiteral("font-weight:700; border-bottom: 2px solid %1;").arg(c.name()));
    canvas()->setFocus();
}

void MainWindow::onAlignment(Qt::Alignment a) {
    canvas()->setAlignment(a);
    updateToolbarState();
    canvas()->setFocus();
}

void MainWindow::onLineSpacingChanged(int index) {
    if (index < 0) return;
    const int pct = m_spacingCombo->itemData(index).toInt();
    QTextCursor c = canvas()->textCursor();
    QTextBlockFormat bf;
    bf.setLineHeight(pct, QTextBlockFormat::ProportionalHeight);
    c.mergeBlockFormat(bf);
    canvas()->setFocus();
}

void MainWindow::onToggleBulletList() {
    QTextCursor c = canvas()->textCursor();
    if (c.currentList() && c.currentList()->format().style() == QTextListFormat::ListDisc) {
        QTextBlockFormat bf;
        bf.setObjectIndex(-1);
        c.setBlockFormat(bf);
    } else {
        c.createList(QTextListFormat::ListDisc);
    }
    canvas()->setFocus();
    updateToolbarState();
}

void MainWindow::onToggleNumberedList() {
    QTextCursor c = canvas()->textCursor();
    if (c.currentList() && c.currentList()->format().style() == QTextListFormat::ListDecimal) {
        QTextBlockFormat bf;
        bf.setObjectIndex(-1);
        c.setBlockFormat(bf);
    } else {
        c.createList(QTextListFormat::ListDecimal);
    }
    canvas()->setFocus();
    updateToolbarState();
}

void MainWindow::onInsertTable() {
    InsertTableDialog dlg(canvas()->paperTheme(), this);
    if (dlg.exec() == QDialog::Accepted) {
        const TableOptions o = dlg.options();
        canvas()->insertStyledTable(o.rows, o.columns, o.styleHeaderRow, o.cellPadding,
                                    o.borderColor, o.headerBgColor);
        canvas()->setFocus();
    }
}

void MainWindow::onInsertOrResizeImage() {
    QString existingName;
    int ew = 0, eh = 0;
    const bool resizing = canvas()->hasImageAtCursor(&existingName, &ew, &eh);
    InsertImageDialog dlg(canvas()->contentWidthPx(), resizing ? existingName : QString(), ew, eh, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const ImageOptions o = dlg.options();
    if (resizing && (o.filePath == existingName || o.filePath.isEmpty())) {
        canvas()->resizeImageAtCursor(o.widthPx, o.heightPx);
    } else if (!o.filePath.isEmpty()) {
        canvas()->insertImageFromPath(o.filePath, o.widthPx, o.heightPx);
    }
    canvas()->setFocus();
}

void MainWindow::onEditHeaderFooter() {
    HeaderFooterDialog dlg(m_meta, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_meta = dlg.updatedMeta(m_meta);
        m_isModified = true;
        m_canvasHost->setDocumentMeta(m_meta);
        updateWindowTitle();
    }
}

void MainWindow::onToggleFindBar() {
    const bool vis = !m_findBar->isVisible();
    m_findBar->setVisible(vis);
    m_btnFind->setChecked(vis);
    if (vis) {
        m_findEdit->setFocus();
        m_findEdit->selectAll();
    } else {
        canvas()->setFocus();
    }
}

void MainWindow::onFindNext() {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) return;
    if (!canvas()->find(needle)) {
        QTextCursor c = canvas()->textCursor();
        c.movePosition(QTextCursor::Start);
        canvas()->setTextCursor(c);
        canvas()->find(needle);
    }
}

void MainWindow::onReplaceOne() {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) return;
    QTextCursor c = canvas()->textCursor();
    if (c.hasSelection() && c.selectedText().compare(needle, Qt::CaseInsensitive) == 0) {
        c.insertText(m_replaceEdit->text());
    }
    onFindNext();
}

void MainWindow::onReplaceAll() {
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) return;
    QTextCursor c(canvas()->document());
    c.beginEditBlock();
    int count = 0;
    while (true) {
        c = canvas()->document()->find(needle, c);
        if (c.isNull()) break;
        c.insertText(m_replaceEdit->text());
        ++count;
    }
    c.endEditBlock();
    m_aiResultLabel->setVisible(true);
    m_aiResultLabel->setText(i18n("Înlocuiri efectuate: %1", "Replacements made: %1").arg(count));
}

void MainWindow::onZoomChanged(int percent) {
    m_lastZoom = percent;
    m_canvasHost->setZoomPercent(percent);
}

void MainWindow::onCursorChanged() {
    updateToolbarState();
}

void MainWindow::updateToolbarState() {
    m_updatingToolbar = true;
    const QTextCursor c = canvas()->textCursor();
    const QTextCharFormat cf = c.charFormat();
    m_btnBold->setChecked(cf.fontWeight() >= QFont::Bold);
    m_btnItalic->setChecked(cf.fontItalic());
    m_btnUnderline->setChecked(cf.fontUnderline());
    m_btnStrike->setChecked(cf.fontStrikeOut());

    if (cf.fontPointSize() > 0) {
        m_sizeCombo->setCurrentText(QString::number(static_cast<int>(cf.fontPointSize())));
    }
    const QString curFam = cf.fontFamilies().toStringList().value(0);
    if (!curFam.isEmpty()) {
        m_fontCombo->setCurrentFont(QFont(curFam));
    }

    const Qt::Alignment al = canvas()->alignment();
    m_btnAlignLeft->setChecked(al & Qt::AlignLeft || al == 0);
    m_btnAlignCenter->setChecked(al & Qt::AlignCenter);
    m_btnAlignRight->setChecked(al & Qt::AlignRight);
    m_btnAlignJustify->setChecked(al & Qt::AlignJustify);

    const auto pStyle = detectParagraphStyle(c);
    m_styleCombo->setCurrentIndex(static_cast<int>(pStyle));

    QTextList *list = c.currentList();
    m_btnBullet->setChecked(list && list->format().style() == QTextListFormat::ListDisc);
    m_btnNumbered->setChecked(list && list->format().style() == QTextListFormat::ListDecimal);
    m_updatingToolbar = false;
}

void MainWindow::onDocumentModified() {
    m_isModified = true;
    updateWindowTitle();
    m_statsTimer->start();
}

void MainWindow::refreshOutline() {
    const auto entries = extractOutline(canvas()->document());
    m_outlineTree->clear();
    m_outlineEmpty->setVisible(entries.isEmpty());
    m_outlineTree->setVisible(!entries.isEmpty());

    for (const auto &e : entries) {
        auto *item = new QTreeWidgetItem(m_outlineTree);
        const QString prefix = (e.level == 1) ? QString() : (e.level == 2 ? QStringLiteral("  ") : QStringLiteral("    "));
        item->setText(0, prefix + e.text);
        item->setData(0, Qt::UserRole, e.position);
        QFont f = item->font(0);
        f.setBold(e.level == 1);
        f.setPointSize(e.level == 1 ? 11 : 10);
        item->setFont(0, f);
        item->setForeground(0, e.level == 1 ? QColor(QStringLiteral("#E6ECF5"))
                                              : (e.level == 2 ? QColor(QStringLiteral("#93C5FD"))
                                                              : QColor(QStringLiteral("#8B97A8"))));
    }
}

void MainWindow::onOutlineItemClicked(QTreeWidgetItem *item, int) {
    if (!item) return;
    const int pos = item->data(0, Qt::UserRole).toInt();
    QTextCursor c(canvas()->document());
    c.setPosition(std::min(pos, canvas()->document()->characterCount() - 1));
    canvas()->setTextCursor(c);
    canvas()->ensureCursorVisible();
    const QRect r = canvas()->cursorRect(c);
    const QPoint mapped = canvas()->mapTo(m_scrollArea->widget(), r.topLeft());
    m_scrollArea->ensureVisible(mapped.x(), mapped.y(), 20, 120);
    canvas()->setFocus();
}

void MainWindow::refreshStats() {
    const DocumentStats st = computeStats(canvas()->document());
    const int issues = canvas()->spellHighlighter()
        ? canvas()->spellHighlighter()->countAllIssues(canvas()->document()) : 0;

    m_stWords->setText(i18n("Cuvinte: %1", "Words: %1").arg(st.words));
    m_stChars->setText(i18n("Caractere: %1", "Chars: %1").arg(st.characters));
    m_stParas->setText(i18n("Paragrafe: %1", "Paragraphs: %1").arg(st.paragraphs));
    m_stPages->setText(i18n("Pagini: %1", "Pages: %1").arg(st.pages));
    m_stReadTime->setText(i18n("Timp citire: %1 min", "Read time: %1 min").arg(st.readingMinutes));
    m_stSpell->setText(issues == 0
                           ? i18n("✓ Ortografie: 0", "✓ Spellcheck: 0")
                           : i18n("⚠ Ortografie: %1", "⚠ Spellcheck: %1").arg(issues));
    m_stSpell->setStyleSheet(issues == 0
                                 ? QStringLiteral("color:#22C55E; font-size:11px; padding:0 6px;")
                                 : QStringLiteral("color:#F59E0B; font-size:11px; padding:0 6px;"));
    m_stLang->setText(currentLang() == Lang::RO ? QStringLiteral("RO") : QStringLiteral("EN"));
}

void MainWindow::onAiProofread() {
    const QString plain = canvas()->toPlainText();
    const bool isRo = m_checker.looksRomanian(plain);
    const CorrectionResult res = correctAndImproveText(plain, isRo);
    AiCorrectionDialog dlg(res, this);
    if (dlg.exec() == QDialog::Accepted && res.totalFixes > 0) {
        // Apply replacements while keeping paragraph structure
        QTextCursor cur(canvas()->document());
        cur.beginEditBlock();
        cur.select(QTextCursor::Document);
        const QStringList correctedLines = res.correctedText.split(QLatin1Char('\n'));
        int idx = 0;
        for (QTextBlock b = canvas()->document()->begin(); b.isValid() && idx < correctedLines.size(); b = b.next(), ++idx) {
            if (b.text() != correctedLines[idx]) {
                QTextCursor bc(b);
                bc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                bc.insertText(correctedLines[idx]);
            }
        }
        cur.endEditBlock();
        m_aiResultLabel->setVisible(true);
        m_aiResultLabel->setText(i18n("✓ Corecții aplicate: %1", "✓ Corrections applied: %1").arg(res.totalFixes));
    }
}

void MainWindow::onAiWriteTemplate() {
    LocalWriterDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) return;
    const QString html = generateTemplateHtml(dlg.request());
    QTextCursor c = canvas()->textCursor();
    if (dlg.replaceDocument()) {
        canvas()->document()->setHtml(html);
    } else {
        c.insertHtml(html);
    }
    m_aiResultLabel->setVisible(true);
    m_aiResultLabel->setText(i18n("✓ Document structurat inserat local.", "✓ Structured document inserted locally."));
    refreshOutline();
    refreshStats();
}

void MainWindow::onAiTranslateRoEn() {
    const QString src = canvas()->toPlainText();
    if (src.trimmed().isEmpty()) return;
    const QString tr = translateDocumentText(src, TranslateDirection::RoToEn);
    canvas()->setPlainText(tr);
    if (auto *sh = canvas()->spellHighlighter()) sh->setRomanianMode(false);
    m_aiResultLabel->setVisible(true);
    m_aiResultLabel->setText(i18n("✓ Document tradus local RO → EN.", "✓ Document translated locally RO → EN."));
    refreshStats();
}

void MainWindow::onAiTranslateEnRo() {
    const QString src = canvas()->toPlainText();
    if (src.trimmed().isEmpty()) return;
    const QString tr = translateDocumentText(src, TranslateDirection::EnToRo);
    canvas()->setPlainText(tr);
    if (auto *sh = canvas()->spellHighlighter()) sh->setRomanianMode(true);
    m_aiResultLabel->setVisible(true);
    m_aiResultLabel->setText(i18n("✓ Document tradus local EN → RO.", "✓ Document translated locally EN → RO."));
    refreshStats();
}

void MainWindow::onAiSummarize() {
    const QString src = canvas()->toPlainText();
    if (src.trimmed().isEmpty()) return;
    const SummaryResult res = summarizeDocumentText(src, 5);
    AiSummaryDialog dlg(res, this);
    if (dlg.exec() == QDialog::Accepted && dlg.shouldInsert()) {
        QTextCursor c(canvas()->document());
        c.movePosition(QTextCursor::End);
        c.insertBlock();
        c.insertHtml(dlg.summaryHtml());
        refreshOutline();
        refreshStats();
    }
}

void MainWindow::loadRichSampleDocument() {
    m_meta.title = QStringLiteral("Raport Tehnic OmaWord 2026");
    m_meta.headerText = QStringLiteral("OmaWord Studio  ·  Raport executiv intern  ·  {date}");
    m_meta.footerText = QStringLiteral("Generat 100% local în Ryoku Linux  ·  Pagina {page} din {pages}");
    m_meta.showHeader = true;
    m_meta.showFooter = true;
    m_meta.showPageNumbers = true;

    const QString html = QStringLiteral(R"HTML(
<h1 style="color:#0F172A; font-family:Inter; font-size:22pt; margin-bottom:6px;">Raport executiv: Platforma OmaWord</h1>
<p style="color:#64748B; font-size:10.5pt; margin-top:0; margin-bottom:14px;"><i>Întocmit de Andrei · Studio nativ C++20 &amp; Qt6 · 2026</i></p>

<h2 style="color:#1E3A8A; font-family:Inter; font-size:15pt; margin-top:14px; margin-bottom:6px;">1. Viziune și obiective</h2>
<p style="font-size:11pt; line-height:135%; color:#1A202C;"><b>OmaWord</b> este un procesor de text nativ, ultra-rapid, construit pentru productivitate profesională pe Linux. Pornirea instantanee, interfața curată în stil <b>Dark Studio</b> și procesarea <b>100% locală</b> oferă control complet asupra documentelor oficiale, fără dependențe cloud.</p>

<h3 style="color:#1A202C; font-family:Inter; font-size:12.5pt; margin-top:10px; margin-bottom:4px;">Funcționalități principale</h3>
<ul style="font-size:10.5pt; color:#1A202C;">
  <li>Editare bogată cu stiluri (<b>Titlu 1 / 2 / 3</b>, <i>Citat</i>, <code>Cod</code>), liste și aliniere completă.</li>
  <li>Import și export real pentru <b>DOCX</b>, <b>ODT</b>, <b>HTML</b>, <b>Markdown</b>, <b>TXT</b> și <b>PDF A4</b> cu numerotare pagini.</li>
  <li>Verificare ortografică și restaurare diacritice românești complet offline, cu sugestii la clic dreapta.</li>
  <li>Asistent <b>AI Local Studio</b> pentru corectare, generare de șabloane, traducere RO ↔ EN și rezumat extractiv.</li>
</ul>

<h2 style="color:#1E3A8A; font-family:Inter; font-size:15pt; margin-top:14px; margin-bottom:6px;">2. Rezultate și indicatori de performanță</h2>
<table width="100%" cellspacing="0" cellpadding="7" style="border-collapse:collapse; border:1px solid #94A3B8; margin-top:6px; margin-bottom:12px;">
  <thead>
    <tr style="background-color:#1E3A8A; color:#FFFFFF;">
      <th align="left">Componentă</th>
      <th align="left">Tehnologie</th>
      <th align="left">Performanță măsurată</th>
      <th align="left">Stare</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td><b>Motor randare UI</b></td>
      <td>C++20 + Qt6 Widgets</td>
      <td>Pornire sub 120 ms</td>
      <td style="color:#15803D;"><b>Activ</b></td>
    </tr>
    <tr style="background-color:#F1F5F9;">
      <td><b>Import / Export DOCX</b></td>
      <td>libzip + pugixml nativ</td>
      <td>Runde complete &lt; 10 ms</td>
      <td style="color:#15803D;"><b>Verificat</b></td>
    </tr>
    <tr>
      <td><b>Export PDF A4</b></td>
      <td>QPrinter + antet/subsol</td>
      <td>Pagina X din Y reală</td>
      <td style="color:#15803D;"><b>Verificat</b></td>
    </tr>
    <tr style="background-color:#F1F5F9;">
      <td><b>AI Local Studio</b></td>
      <td>Offline RO/EN (fără cloud)</td>
      <td>Corecție instantanee</td>
      <td style="color:#15803D;"><b>Activ</b></td>
    </tr>
  </tbody>
</table>

<h2 style="color:#1E3A8A; font-family:Inter; font-size:15pt; margin-top:14px; margin-bottom:6px;">3. Concluzii și pași următori</h2>
<p style="font-size:11pt; line-height:135%; color:#1A202C; background-color:#F1F5F9; padding:8px 14px;"><i>„Un instrument bun dispare în fundal și lasă autorul să se concentreze exclusiv pe claritatea ideilor.”</i></p>
<p style="font-size:10.5pt; color:#1A202C;">Toate modulele au fost validate prin suita automată <b>Qt6::Test</b>. Documentul poate fi exportat direct în format PDF A4 sau DOCX pentru distribuire imediată.</p>
)HTML");

    canvas()->document()->setHtml(html);
    m_isModified = false;
    m_canvasHost->setDocumentMeta(m_meta);
    refreshOutline();
    refreshStats();
    updateWindowTitle();
}

} // namespace omaword
