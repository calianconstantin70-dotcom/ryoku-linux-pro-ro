#include "mainwindow.hpp"
#include "i18n.hpp"
#include "io_formats.hpp"
#include "theme.hpp"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QColorDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPainter>
#include <QScrollArea>
#include <QShortcut>
#include <QStatusBar>
#include <QVBoxLayout>

#include <algorithm>

namespace omagrid {

namespace {
QFrame *makeVSep(QWidget *parent) {
    auto *f = new QFrame(parent);
    f->setObjectName(QStringLiteral("vSep"));
    f->setFrameShape(QFrame::VLine);
    return f;
}
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setStyleSheet(theme::buildStyleSheet());
    resize(1340, 800);
    setMinimumSize(900, 560);

    m_model = new SheetModel(&m_wb, this);
    buildUi();
    setupShortcuts();

    connect(&I18n::instance(), &I18n::languageChanged, this, [this](Lang) {
        retranslate();
    });
    connect(m_model, &SheetModel::workbookEdited, this, [this]() {
        syncFormulaAndFormatFromSelection();
        updateSelectionSummary();
        updateWindowTitle();
        refreshChartAndAi(true);
    });

    // Load rich Romanian Budget RON sample on fresh launch so studio opens alive
    m_wb.loadTemplate(TemplateKind::BudgetRON);
    m_model->notifyAllChanged();
    applyColumnAndRowSizes();
    rebuildSheetTabs();
    m_table->setCurrentIndex(m_model->index(2, 1));
    syncFormulaAndFormatFromSelection();
    updateSelectionSummary();
    refreshChartAndAi(true);
    updateWindowTitle();
    retranslate();
}

MainWindow::~MainWindow() {
    if (m_table)
        m_table->setModel(nullptr);
    if (m_model)
        m_model->detachWorkbook();
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    buildTopBar(outer);
    buildFormatBar(outer);
    buildFindBar(outer);
    buildFormulaBar(outer);

    // Main horizontal splitter: grid + collapsible right studio panel
    m_splitter = new QSplitter(Qt::Horizontal, central);
    m_splitter->setHandleWidth(1);
    m_splitter->setChildrenCollapsible(true);

    m_table = new QTableView(m_splitter);
    m_table->setModel(m_model);
    m_table->setItemDelegate(new GridCellDelegate(m_table));
    m_table->setAlternatingRowColors(false);
    m_table->setShowGrid(true);
    m_table->setWordWrap(false);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked |
                             QAbstractItemView::EditKeyPressed |
                             QAbstractItemView::AnyKeyPressed);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->horizontalHeader()->setDefaultSectionSize(118);
    m_table->horizontalHeader()->setMinimumSectionSize(38);
    m_table->horizontalHeader()->setHighlightSections(true);
    m_table->verticalHeader()->setDefaultSectionSize(26);
    m_table->verticalHeader()->setMinimumSectionSize(20);
    m_table->verticalHeader()->setFixedWidth(44);
    m_table->verticalHeader()->setHighlightSections(true);
    m_table->installEventFilter(this);

    m_studioTabs = new QTabWidget(m_splitter);
    m_studioTabs->setObjectName(QStringLiteral("studioPanel"));
    m_studioTabs->setMinimumWidth(300);
    m_studioTabs->setMaximumWidth(560);

    m_chartWidget = new ChartWidget(m_studioTabs);
    m_aiPanel = new LocalAiPanel(m_studioTabs);
    m_studioTabs->addTab(m_chartWidget, trs("panel.chart_tab"));
    m_studioTabs->addTab(m_aiPanel, trs("panel.ai_tab"));
    m_studioTabs->setVisible(false);

    m_splitter->addWidget(m_table);
    m_splitter->addWidget(m_studioTabs);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setSizes({920, 420});
    outer->addWidget(m_splitter, 1);

    buildSheetBar(outer);
    setCentralWidget(central);

    // Status bar (24px)
    auto *sb = statusBar();
    sb->setFixedHeight(24);
    sb->setSizeGripEnabled(true);
    m_statusMsgLbl = new QLabel(trs("status.ready"), sb);
    m_statusMsgLbl->setObjectName(QStringLiteral("mutedLabel"));
    m_statsLbl = new QLabel(sb);
    m_statsLbl->setObjectName(QStringLiteral("mutedLabel"));
    sb->addWidget(m_statusMsgLbl, 1);
    sb->addPermanentWidget(m_statsLbl);

    // Signals
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, [this]() {
                syncFormulaAndFormatFromSelection();
                updateSelectionSummary();
                refreshChartAndAi(false);
            });
    connect(m_table->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex &, const QModelIndex &) {
                syncFormulaAndFormatFromSelection();
                updateSelectionSummary();
            });
    connect(m_table, &QTableView::customContextMenuRequested, this, &MainWindow::showGridContextMenu);

    connect(m_table->horizontalHeader(), &QHeaderView::sectionResized, this,
            [this](int logicalIdx, int, int newSize) {
                if (!m_syncingUi)
                    m_wb.activeSheet().colWidths.insert(logicalIdx, newSize);
            });
    connect(m_table->verticalHeader(), &QHeaderView::sectionResized, this,
            [this](int logicalIdx, int, int newSize) {
                if (!m_syncingUi)
                    m_wb.activeSheet().rowHeights.insert(logicalIdx, newSize);
            });

    connect(m_chartWidget, &ChartWidget::refreshRequested, this, [this]() {
        refreshChartAndAi(false);
    });
    connect(m_chartWidget, &ChartWidget::statusMessage, this, [this](const QString &m) {
        showStatus(m);
    });
    connect(m_aiPanel, &LocalAiPanel::insertFormulaRequested, this, [this](const QString &f) {
        const QModelIndex idx = m_table->currentIndex();
        const int r = idx.isValid() ? idx.row() : 0;
        const int c = idx.isValid() ? idx.column() : 0;
        m_wb.setCellInput(m_wb.activeSheetIndex(), r, c, f, true);
        m_model->notifyAllChanged();
        m_table->setCurrentIndex(m_model->index(r, c));
        syncFormulaAndFormatFromSelection();
        updateSelectionSummary();
        updateWindowTitle();
        refreshChartAndAi(true);
        showStatus(trs("ai.inserted").arg(formatAddress(r, c), f));
    });
}

void MainWindow::buildTopBar(QVBoxLayout *outer) {
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("topBar"));
    bar->setFixedHeight(32);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(8, 0, 8, 0);
    lay->setSpacing(4);

    // App badge
    auto *badge = new QLabel(QStringLiteral("OmaGrid"), bar);
    badge->setObjectName(QStringLiteral("appBadge"));
    lay->addWidget(badge);
    lay->addSpacing(6);

    auto makeTopBtn = [&](const QString &text) {
        auto *b = new QToolButton(bar);
        b->setText(text);
        b->setCursor(Qt::PointingHandCursor);
        lay->addWidget(b);
        return b;
    };

    m_newBtn = makeTopBtn(trs("top.new"));
    m_openBtn = makeTopBtn(trs("top.open"));
    m_saveBtn = makeTopBtn(trs("top.save"));
    m_pdfBtn = makeTopBtn(trs("top.pdf"));
    lay->addWidget(makeVSep(bar));
    m_undoBtn = makeTopBtn(QStringLiteral("↶"));
    m_redoBtn = makeTopBtn(QStringLiteral("↷"));
    lay->addStretch();

    m_chartBtn = makeTopBtn(trs("top.chart"));
    m_chartBtn->setCheckable(true);
    m_aiBtn = makeTopBtn(trs("top.ai"));
    m_aiBtn->setCheckable(true);
    lay->addWidget(makeVSep(bar));

    m_langBtn = new QPushButton(QStringLiteral("RO"), bar);
    m_langBtn->setObjectName(QStringLiteral("langToggle"));
    m_langBtn->setCursor(Qt::PointingHandCursor);
    lay->addWidget(m_langBtn);

    outer->addWidget(bar);

    connect(m_newBtn, &QToolButton::clicked, this, [this]() {
        if (!confirmDiscardIfDirty())
            return;
        m_wb.resetNew();
        m_model->notifyAllChanged();
        applyColumnAndRowSizes();
        rebuildSheetTabs();
        m_table->setCurrentIndex(m_model->index(0, 0));
        syncFormulaAndFormatFromSelection();
        updateSelectionSummary();
        updateWindowTitle();
        refreshChartAndAi(true);
    });
    connect(m_openBtn, &QToolButton::clicked, this, [this]() {
        if (!confirmDiscardIfDirty())
            return;
        const QString p = QFileDialog::getOpenFileName(this, trs("dlg.open_title"), {}, trs("dlg.filter_open"));
        if (!p.isEmpty())
            openFile(p);
    });
    connect(m_saveBtn, &QToolButton::clicked, this, [this]() { saveFile(false); });
    connect(m_pdfBtn, &QToolButton::clicked, this, [this]() {
        const QString def = m_wb.activeSheet().name + QStringLiteral(".pdf");
        const QString out = QFileDialog::getSaveFileName(this, trs("dlg.pdf_title"), def, QStringLiteral("PDF (*.pdf)"));
        if (out.isEmpty())
            return;
        QString err;
        if (io::exportPdf(out, m_wb, m_wb.activeSheetIndex(), err))
            showStatus(trs("status.pdf_exported").arg(out));
        else
            showStatus(trs("status.error").arg(err));
    });
    connect(m_undoBtn, &QToolButton::clicked, this, [this]() {
        if (m_wb.undo()) {
            m_model->notifyAllChanged();
            rebuildSheetTabs();
            applyColumnAndRowSizes();
            syncFormulaAndFormatFromSelection();
            updateSelectionSummary();
            updateWindowTitle();
            refreshChartAndAi(true);
        }
    });
    connect(m_redoBtn, &QToolButton::clicked, this, [this]() {
        if (m_wb.redo()) {
            m_model->notifyAllChanged();
            rebuildSheetTabs();
            applyColumnAndRowSizes();
            syncFormulaAndFormatFromSelection();
            updateSelectionSummary();
            updateWindowTitle();
            refreshChartAndAi(true);
        }
    });
    connect(m_chartBtn, &QToolButton::clicked, this, [this](bool checked) {
        if (checked) {
            m_aiBtn->setChecked(false);
            showStudioPanel(0, true);
        } else {
            m_studioTabs->setVisible(false);
        }
    });
    connect(m_aiBtn, &QToolButton::clicked, this, [this](bool checked) {
        if (checked) {
            m_chartBtn->setChecked(false);
            showStudioPanel(1, true);
        } else {
            m_studioTabs->setVisible(false);
        }
    });
    connect(m_langBtn, &QPushButton::clicked, this, []() {
        I18n::instance().toggle();
    });
}

void MainWindow::buildFormatBar(QVBoxLayout *outer) {
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("formatBar"));
    bar->setFixedHeight(34);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(8, 0, 8, 0);
    lay->setSpacing(3);

    // Fast curated font family list (avoids slow QFontDatabase scan at startup)
    m_fontCombo = new QComboBox(bar);
    m_fontCombo->addItems({QStringLiteral("Inter"), QStringLiteral("DejaVu Sans"),
                           QStringLiteral("Noto Sans"), QStringLiteral("JetBrains Mono"),
                           QStringLiteral("Liberation Serif"), QStringLiteral("Cantarell")});
    m_fontCombo->setFixedWidth(122);
    lay->addWidget(m_fontCombo);

    m_sizeSpin = new QSpinBox(bar);
    m_sizeSpin->setRange(7, 48);
    m_sizeSpin->setValue(11);
    m_sizeSpin->setFixedWidth(48);
    lay->addWidget(m_sizeSpin);

    lay->addWidget(makeVSep(bar));

    auto makeFmtBtn = [&](const QString &text, bool checkable = false) {
        auto *b = new QToolButton(bar);
        b->setText(text);
        b->setCheckable(checkable);
        b->setCursor(Qt::PointingHandCursor);
        lay->addWidget(b);
        return b;
    };

    m_boldBtn = makeFmtBtn(QStringLiteral("B"), true);
    m_boldBtn->setStyleSheet(QStringLiteral("font-weight:800;min-width:24px;"));
    m_italicBtn = makeFmtBtn(QStringLiteral("I"), true);
    m_italicBtn->setStyleSheet(QStringLiteral("font-style:italic;font-weight:700;min-width:24px;"));
    m_underlineBtn = makeFmtBtn(QStringLiteral("U"), true);
    m_underlineBtn->setStyleSheet(QStringLiteral("text-decoration:underline;font-weight:700;min-width:24px;"));

    m_fgColorBtn = makeFmtBtn(QStringLiteral("A"));
    m_fgColorBtn->setStyleSheet(QStringLiteral("font-weight:800;border-bottom:2px solid #4F8CFF;min-width:24px;"));
    m_bgColorBtn = makeFmtBtn(QStringLiteral("◧"));
    m_bgColorBtn->setStyleSheet(QStringLiteral("border-bottom:2px solid #182233;min-width:24px;"));

    lay->addWidget(makeVSep(bar));

    auto makeAlignIcon = [](HAlign a) {
        QPixmap pm(16, 16);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setPen(QPen(QColor(QStringLiteral("#E6ECF5")), 1.6, Qt::SolidLine, Qt::RoundCap));
        const int ys[] = {4, 8, 12};
        const int ws[] = {12, 8, 10};
        for (int i = 0; i < 3; ++i) {
            int x0 = 2;
            if (a == HAlign::Center) x0 = (16 - ws[i]) / 2;
            else if (a == HAlign::Right) x0 = 14 - ws[i];
            p.drawLine(x0, ys[i], x0 + ws[i], ys[i]);
        }
        return QIcon(pm);
    };
    m_alignLBtn = makeFmtBtn(QString(), true);
    m_alignLBtn->setIcon(makeAlignIcon(HAlign::Left));
    m_alignLBtn->setIconSize(QSize(15, 15));
    m_alignCBtn = makeFmtBtn(QString(), true);
    m_alignCBtn->setIcon(makeAlignIcon(HAlign::Center));
    m_alignCBtn->setIconSize(QSize(15, 15));
    m_alignRBtn = makeFmtBtn(QString(), true);
    m_alignRBtn->setIcon(makeAlignIcon(HAlign::Right));
    m_alignRBtn->setIconSize(QSize(15, 15));
    m_borderBtn = makeFmtBtn(QStringLiteral("⊞"), true);

    lay->addWidget(makeVSep(bar));

    m_numFmtCombo = new QComboBox(bar);
    m_numFmtCombo->setFixedWidth(96);
    m_numFmtCombo->addItem(trs("num.general"), static_cast<int>(NumberFormat::General));
    m_numFmtCombo->addItem(trs("num.number"), static_cast<int>(NumberFormat::Number));
    m_numFmtCombo->addItem(trs("num.ron"), static_cast<int>(NumberFormat::CurrencyRON));
    m_numFmtCombo->addItem(trs("num.eur"), static_cast<int>(NumberFormat::CurrencyEUR));
    m_numFmtCombo->addItem(trs("num.gbp"), static_cast<int>(NumberFormat::CurrencyGBP));
    m_numFmtCombo->addItem(trs("num.percent"), static_cast<int>(NumberFormat::Percent));
    m_numFmtCombo->addItem(trs("num.date"), static_cast<int>(NumberFormat::Date));
    lay->addWidget(m_numFmtCombo);

    m_decMinusBtn = makeFmtBtn(QStringLiteral(".0−"));
    m_decPlusBtn = makeFmtBtn(QStringLiteral(".0+"));

    lay->addWidget(makeVSep(bar));

    m_insRowBtn = makeFmtBtn(trs("fmt.ins_row"));
    m_delRowBtn = makeFmtBtn(trs("fmt.del_row"));
    m_insColBtn = makeFmtBtn(trs("fmt.ins_col"));
    m_delColBtn = makeFmtBtn(trs("fmt.del_col"));

    lay->addWidget(makeVSep(bar));

    m_sortAzBtn = makeFmtBtn(trs("fmt.sort_az"));
    m_sortZaBtn = makeFmtBtn(trs("fmt.sort_za"));

    lay->addStretch();

    m_findBtn = makeFmtBtn(trs("fmt.find"));

    m_tplBtn = new QToolButton(bar);
    m_tplBtn->setText(trs("fmt.templates"));
    m_tplBtn->setPopupMode(QToolButton::InstantPopup);
    m_tplMenu = new QMenu(m_tplBtn);
    m_actBudget = m_tplMenu->addAction(trs("fmt.tpl_budget"), this, [this]() { loadSampleTemplate(TemplateKind::BudgetRON); });
    m_actInvoice = m_tplMenu->addAction(trs("fmt.tpl_invoice"), this, [this]() { loadSampleTemplate(TemplateKind::InvoiceRO); });
    m_actInventory = m_tplMenu->addAction(trs("fmt.tpl_inventory"), this, [this]() { loadSampleTemplate(TemplateKind::Inventory); });
    m_actGrades = m_tplMenu->addAction(trs("fmt.tpl_grades"), this, [this]() { loadSampleTemplate(TemplateKind::Grades); });
    m_tplBtn->setMenu(m_tplMenu);
    lay->addWidget(m_tplBtn);

    outer->addWidget(bar);

    // Format connections
    connect(m_fontCombo, &QComboBox::currentTextChanged, this, [this](const QString &fam) {
        if (!m_syncingUi)
            applyStyleMutator([&](CellStyle &s) { s.fontFamily = fam; });
    });
    connect(m_sizeSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int sz) {
        if (!m_syncingUi)
            applyStyleMutator([&](CellStyle &s) { s.fontSize = sz; });
    });
    connect(m_boldBtn, &QToolButton::clicked, this, [this](bool on) {
        applyStyleMutator([&](CellStyle &s) { s.bold = on; });
    });
    connect(m_italicBtn, &QToolButton::clicked, this, [this](bool on) {
        applyStyleMutator([&](CellStyle &s) { s.italic = on; });
    });
    connect(m_underlineBtn, &QToolButton::clicked, this, [this](bool on) {
        applyStyleMutator([&](CellStyle &s) { s.underline = on; });
    });
    connect(m_fgColorBtn, &QToolButton::clicked, this, [this]() { pickColor(false); });
    connect(m_bgColorBtn, &QToolButton::clicked, this, [this]() { pickColor(true); });
    connect(m_alignLBtn, &QToolButton::clicked, this, [this]() {
        applyStyleMutator([](CellStyle &s) { s.hAlign = HAlign::Left; });
    });
    connect(m_alignCBtn, &QToolButton::clicked, this, [this]() {
        applyStyleMutator([](CellStyle &s) { s.hAlign = HAlign::Center; });
    });
    connect(m_alignRBtn, &QToolButton::clicked, this, [this]() {
        applyStyleMutator([](CellStyle &s) { s.hAlign = HAlign::Right; });
    });
    connect(m_borderBtn, &QToolButton::clicked, this, [this](bool on) {
        applyStyleMutator([&](CellStyle &s) { s.border = on; });
    });
    connect(m_numFmtCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (m_syncingUi)
            return;
        const auto fmt = static_cast<NumberFormat>(m_numFmtCombo->itemData(idx).toInt());
        applyStyleMutator([&](CellStyle &s) { s.numFmt = fmt; });
    });
    connect(m_decMinusBtn, &QToolButton::clicked, this, [this]() {
        applyStyleMutator([](CellStyle &s) { s.decimals = std::max(0, s.decimals - 1); });
    });
    connect(m_decPlusBtn, &QToolButton::clicked, this, [this]() {
        applyStyleMutator([](CellStyle &s) { s.decimals = std::min(6, s.decimals + 1); });
    });

    connect(m_insRowBtn, &QToolButton::clicked, this, [this]() {
        const int r = std::max(0, m_table->currentIndex().row());
        m_wb.insertRow(m_wb.activeSheetIndex(), r, true);
        m_model->notifyAllChanged();
        updateWindowTitle();
    });
    connect(m_delRowBtn, &QToolButton::clicked, this, [this]() {
        const int r = std::max(0, m_table->currentIndex().row());
        m_wb.deleteRow(m_wb.activeSheetIndex(), r, true);
        m_model->notifyAllChanged();
        updateWindowTitle();
    });
    connect(m_insColBtn, &QToolButton::clicked, this, [this]() {
        const int c = std::max(0, m_table->currentIndex().column());
        m_wb.insertColumn(m_wb.activeSheetIndex(), c, true);
        m_model->notifyAllChanged();
        applyColumnAndRowSizes();
        updateWindowTitle();
    });
    connect(m_delColBtn, &QToolButton::clicked, this, [this]() {
        const int c = std::max(0, m_table->currentIndex().column());
        m_wb.deleteColumn(m_wb.activeSheetIndex(), c, true);
        m_model->notifyAllChanged();
        applyColumnAndRowSizes();
        updateWindowTitle();
    });
    connect(m_sortAzBtn, &QToolButton::clicked, this, [this]() {
        const int c = std::max(0, m_table->currentIndex().column());
        const int hdr = std::max(0, m_table->currentIndex().row() > 0 ? 1 : 0);
        m_wb.sortByColumn(m_wb.activeSheetIndex(), c, true, hdr, true);
        m_model->notifyAllChanged();
        updateWindowTitle();
        showStatus(trs("status.sorted").arg(colToLetters(c)));
    });
    connect(m_sortZaBtn, &QToolButton::clicked, this, [this]() {
        const int c = std::max(0, m_table->currentIndex().column());
        const int hdr = std::max(0, m_table->currentIndex().row() > 0 ? 1 : 0);
        m_wb.sortByColumn(m_wb.activeSheetIndex(), c, false, hdr, true);
        m_model->notifyAllChanged();
        updateWindowTitle();
        showStatus(trs("status.sorted").arg(colToLetters(c)));
    });
    connect(m_findBtn, &QToolButton::clicked, this, [this]() {
        m_findBar->setVisible(true);
        m_findEdit->setFocus();
        m_findEdit->selectAll();
    });
}

void MainWindow::buildFindBar(QVBoxLayout *outer) {
    m_findBar = new QWidget(this);
    m_findBar->setObjectName(QStringLiteral("findBar"));
    m_findBar->setFixedHeight(32);
    auto *lay = new QHBoxLayout(m_findBar);
    lay->setContentsMargins(10, 0, 10, 0);
    lay->setSpacing(6);

    m_findEdit = new QLineEdit(m_findBar);
    m_findEdit->setFixedWidth(260);
    m_findPrevBtn = new QToolButton(m_findBar);
    m_findNextBtn = new QToolButton(m_findBar);
    m_findCountLbl = new QLabel(m_findBar);
    m_findCountLbl->setObjectName(QStringLiteral("mutedLabel"));
    m_findCloseBtn = new QToolButton(m_findBar);
    m_findCloseBtn->setText(QStringLiteral("✕"));

    lay->addWidget(m_findEdit);
    lay->addWidget(m_findPrevBtn);
    lay->addWidget(m_findNextBtn);
    lay->addWidget(m_findCountLbl);
    lay->addStretch();
    lay->addWidget(m_findCloseBtn);

    m_findBar->setVisible(false);
    outer->addWidget(m_findBar);

    connect(m_findEdit, &QLineEdit::textChanged, this, [this]() {
        m_findMatches.clear();
        m_findCursor = -1;
        m_findCountLbl->clear();
    });
    connect(m_findEdit, &QLineEdit::returnPressed, this, [this]() { findNext(false); });
    connect(m_findNextBtn, &QToolButton::clicked, this, [this]() { findNext(false); });
    connect(m_findPrevBtn, &QToolButton::clicked, this, [this]() { findNext(true); });
    connect(m_findCloseBtn, &QToolButton::clicked, this, [this]() {
        m_findBar->setVisible(false);
        m_table->setFocus();
    });
}

void MainWindow::buildFormulaBar(QVBoxLayout *outer) {
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("formulaBar"));
    bar->setFixedHeight(30);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(6, 3, 8, 3);
    lay->setSpacing(4);

    m_addrEdit = new QLineEdit(QStringLiteral("A1"), bar);
    m_addrEdit->setObjectName(QStringLiteral("cellAddr"));
    m_addrEdit->setAlignment(Qt::AlignCenter);

    auto *fx = new QLabel(QStringLiteral("fx"), bar);
    fx->setObjectName(QStringLiteral("fxBadge"));

    m_formulaEdit = new QLineEdit(bar);
    m_formulaEdit->setObjectName(QStringLiteral("formulaEdit"));
    m_formulaEdit->installEventFilter(this);

    lay->addWidget(m_addrEdit);
    lay->addWidget(fx);
    lay->addWidget(m_formulaEdit, 1);

    outer->addWidget(bar);

    connect(m_addrEdit, &QLineEdit::returnPressed, this, &MainWindow::jumpToAddress);
    connect(m_formulaEdit, &QLineEdit::returnPressed, this, &MainWindow::commitFormulaBar);
}

void MainWindow::buildSheetBar(QVBoxLayout *outer) {
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("sheetBar"));
    bar->setFixedHeight(28);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(4, 0, 8, 0);
    lay->setSpacing(0);

    m_addSheetBtn = new QToolButton(bar);
    m_addSheetBtn->setText(QStringLiteral("+"));
    m_addSheetBtn->setFixedSize(28, 26);
    m_addSheetBtn->setCursor(Qt::PointingHandCursor);
    lay->addWidget(m_addSheetBtn);

    auto *tabsHost = new QWidget(bar);
    m_sheetTabsLayout = new QHBoxLayout(tabsHost);
    m_sheetTabsLayout->setContentsMargins(0, 0, 0, 0);
    m_sheetTabsLayout->setSpacing(0);
    lay->addWidget(tabsHost);
    lay->addStretch();

    outer->addWidget(bar);

    connect(m_addSheetBtn, &QToolButton::clicked, this, [this]() {
        m_wb.addSheet();
        m_model->notifySheetSwitched();
        applyColumnAndRowSizes();
        rebuildSheetTabs();
        m_table->setCurrentIndex(m_model->index(0, 0));
        syncFormulaAndFormatFromSelection();
        updateSelectionSummary();
        updateWindowTitle();
    });
}

void MainWindow::setupShortcuts() {
    auto addSc = [this](const QKeySequence &ks, auto fn) {
        auto *sc = new QShortcut(ks, this);
        connect(sc, &QShortcut::activated, this, fn);
    };
    addSc(QKeySequence::New, [this]() { m_newBtn->click(); });
    addSc(QKeySequence::Open, [this]() { m_openBtn->click(); });
    addSc(QKeySequence::Save, [this]() { saveFile(false); });
    addSc(QKeySequence::SaveAs, [this]() { saveFile(true); });
    addSc(QKeySequence::Undo, [this]() { m_undoBtn->click(); });
    addSc(QKeySequence::Redo, [this]() { m_redoBtn->click(); });
    addSc(QKeySequence::Find, [this]() { m_findBtn->click(); });
    addSc(QKeySequence::Copy, [this]() { copySelection(false); });
    addSc(QKeySequence::Cut, [this]() { copySelection(true); });
    addSc(QKeySequence::Paste, [this]() { pasteClipboard(); });
    addSc(QKeySequence(Qt::CTRL | Qt::Key_B), [this]() { m_boldBtn->toggle(); applyStyleMutator([this](CellStyle &s){ s.bold = m_boldBtn->isChecked(); }); });
    addSc(QKeySequence(Qt::CTRL | Qt::Key_I), [this]() { m_italicBtn->toggle(); applyStyleMutator([this](CellStyle &s){ s.italic = m_italicBtn->isChecked(); }); });
    addSc(QKeySequence(Qt::CTRL | Qt::Key_U), [this]() { m_underlineBtn->toggle(); applyStyleMutator([this](CellStyle &s){ s.underline = m_underlineBtn->isChecked(); }); });
    addSc(QKeySequence(Qt::CTRL | Qt::Key_P), [this]() { m_pdfBtn->click(); });
}

void MainWindow::rebuildSheetTabs() {
    while (QLayoutItem *it = m_sheetTabsLayout->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    for (int i = 0; i < m_wb.sheetCount(); ++i) {
        auto *btn = new QToolButton(this);
        btn->setObjectName(QStringLiteral("sheetTab"));
        btn->setText(m_wb.sheet(i).name);
        btn->setCheckable(true);
        btn->setChecked(i == m_wb.activeSheetIndex());
        btn->setCursor(Qt::PointingHandCursor);
        btn->setContextMenuPolicy(Qt::CustomContextMenu);
        btn->installEventFilter(this);
        btn->setProperty("sheetIdx", i);

        connect(btn, &QToolButton::clicked, this, [this, i]() {
            if (i == m_wb.activeSheetIndex()) {
                rebuildSheetTabs();
                return;
            }
            m_wb.setActiveSheetIndex(i);
            m_model->notifySheetSwitched();
            applyColumnAndRowSizes();
            rebuildSheetTabs();
            m_table->setCurrentIndex(m_model->index(0, 0));
            syncFormulaAndFormatFromSelection();
            updateSelectionSummary();
            refreshChartAndAi(true);
        });
        connect(btn, &QToolButton::customContextMenuRequested, this, [this, btn, i](const QPoint &pt) {
            showSheetContextMenu(i, btn->mapToGlobal(pt));
        });
        m_sheetTabsLayout->addWidget(btn);
    }
}

void MainWindow::showSheetContextMenu(int sheetIdx, const QPoint &globalPos) {
    QMenu menu(this);
    menu.addAction(trs("sheet.rename"), this, [this, sheetIdx]() {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, trs("sheet.rename_title"), trs("sheet.rename_prompt"),
            QLineEdit::Normal, m_wb.sheet(sheetIdx).name, &ok);
        if (ok && m_wb.renameSheet(sheetIdx, name)) {
            rebuildSheetTabs();
            m_model->notifyAllChanged();
            updateWindowTitle();
        }
    });
    menu.addAction(trs("sheet.duplicate"), this, [this, sheetIdx]() {
        m_wb.duplicateSheet(sheetIdx);
        m_model->notifySheetSwitched();
        applyColumnAndRowSizes();
        rebuildSheetTabs();
        updateWindowTitle();
    });
    menu.addSeparator();
    menu.addAction(trs("sheet.delete"), this, [this, sheetIdx]() {
        if (m_wb.sheetCount() <= 1) {
            showStatus(trs("sheet.last_sheet_warn"));
            return;
        }
        m_wb.deleteSheet(sheetIdx);
        m_model->notifySheetSwitched();
        applyColumnAndRowSizes();
        rebuildSheetTabs();
        updateWindowTitle();
    });
    menu.exec(globalPos);
}

void MainWindow::applyColumnAndRowSizes() {
    m_syncingUi = true;
    const Sheet &sh = m_wb.activeSheet();
    // Reset default first
    for (int c = 0; c < std::min(sh.colCount, 60); ++c) {
        m_table->setColumnWidth(c, sh.colWidths.value(c, 118));
    }
    for (auto it = sh.rowHeights.cbegin(); it != sh.rowHeights.cend(); ++it) {
        if (it.key() >= 0 && it.key() < sh.rowCount)
            m_table->setRowHeight(it.key(), it.value());
    }
    m_syncingUi = false;
}

void MainWindow::syncFormulaAndFormatFromSelection() {
    const QModelIndex idx = m_table->currentIndex();
    const int r = idx.isValid() ? idx.row() : 0;
    const int c = idx.isValid() ? idx.column() : 0;

    m_syncingUi = true;
    m_addrEdit->setText(formatAddress(r, c));
    const CellData *cd = m_wb.activeSheet().findCell(r, c);
    m_formulaEdit->setText(cd ? cd->rawInput : QString());

    const CellStyle st = cd ? cd->style : CellStyle{};
    m_boldBtn->setChecked(st.bold);
    m_italicBtn->setChecked(st.italic);
    m_underlineBtn->setChecked(st.underline);
    m_borderBtn->setChecked(st.border);
    m_alignLBtn->setChecked(st.hAlign == HAlign::Left);
    m_alignCBtn->setChecked(st.hAlign == HAlign::Center);
    m_alignRBtn->setChecked(st.hAlign == HAlign::Right);
    m_sizeSpin->setValue(st.fontSize > 0 ? st.fontSize : 11);
    if (!st.fontFamily.isEmpty()) {
        const int fi = m_fontCombo->findText(st.fontFamily);
        if (fi >= 0) m_fontCombo->setCurrentIndex(fi);
    }
    const int nfIdx = m_numFmtCombo->findData(static_cast<int>(st.numFmt));
    if (nfIdx >= 0) m_numFmtCombo->setCurrentIndex(nfIdx);
    m_syncingUi = false;

    m_aiPanel->setContext(&m_wb, CellAddr{r, c}, currentSelectionRange());
}

void MainWindow::updateSelectionSummary() {
    const auto ranges = allSelectedRanges();
    if (ranges.isEmpty()) {
        m_statsLbl->clear();
        return;
    }
    const SelectionStats st = m_wb.computeSelectionStats(m_wb.activeSheetIndex(), ranges);
    QStringList parts;
    parts << QStringLiteral("%1: %2").arg(trs("status.cells")).arg(st.nonEmptyCount > 0 ? st.nonEmptyCount : st.totalCells);
    if (st.numericCount > 0) {
        parts << QStringLiteral("%1: %2").arg(trs("status.sum"), formatPlainNumber(st.sum, 2));
        parts << QStringLiteral("%1: %2").arg(trs("status.avg"), formatPlainNumber(st.avg, 2));
        parts << QStringLiteral("Min: %1").arg(formatPlainNumber(st.min, 2));
        parts << QStringLiteral("Max: %1").arg(formatPlainNumber(st.max, 2));
    }
    m_statsLbl->setText(parts.join(QStringLiteral("  |  ")));
}

void MainWindow::updateWindowTitle() {
    const QString name = m_wb.filePath().isEmpty()
                             ? trs("status.untitled")
                             : QFileInfo(m_wb.filePath()).fileName();
    const QString star = m_wb.isDirty() ? QStringLiteral(" •") : QString();
    setWindowTitle(QStringLiteral("%1%2 — %3").arg(name, star, trs("app.title")));
}

CellRange MainWindow::currentSelectionRange() const {
    const auto ranges = allSelectedRanges();
    if (ranges.isEmpty()) {
        const QModelIndex idx = m_table->currentIndex();
        const int r = idx.isValid() ? idx.row() : 0;
        const int c = idx.isValid() ? idx.column() : 0;
        return {r, c, r, c};
    }
    return ranges.first();
}

QVector<CellRange> MainWindow::allSelectedRanges() const {
    QVector<CellRange> out;
    const auto sels = m_table->selectionModel()->selection();
    for (const auto &sr : sels) {
        out.push_back({sr.top(), sr.left(), sr.bottom(), sr.right()});
    }
    if (out.isEmpty() && m_table->currentIndex().isValid()) {
        const int r = m_table->currentIndex().row();
        const int c = m_table->currentIndex().column();
        out.push_back({r, c, r, c});
    }
    return out;
}

void MainWindow::applyStyleMutator(const std::function<void(CellStyle &)> &fn) {
    const auto ranges = allSelectedRanges();
    if (ranges.isEmpty())
        return;
    m_wb.pushUndoSnapshot();
    for (const auto &rg : ranges) {
        m_wb.applyRangeStyle(m_wb.activeSheetIndex(), rg, fn, false);
        m_model->notifyRangeChanged(rg);
    }
    syncFormulaAndFormatFromSelection();
    updateWindowTitle();
}

void MainWindow::pickColor(bool isBg) {
    const QColor initial = isBg ? m_lastBgColor : m_lastFgColor;
    const QColor chosen = QColorDialog::getColor(initial, this,
                                                 isBg ? trs("fmt.bg_color_tip") : trs("fmt.text_color_tip"));
    if (!chosen.isValid())
        return;
    if (isBg) {
        m_lastBgColor = chosen;
        m_bgColorBtn->setStyleSheet(QStringLiteral("border-bottom:2px solid %1;min-width:24px;").arg(chosen.name()));
        applyStyleMutator([&](CellStyle &s) { s.bgColor = chosen; });
    } else {
        m_lastFgColor = chosen;
        m_fgColorBtn->setStyleSheet(QStringLiteral("font-weight:800;border-bottom:2px solid %1;min-width:24px;").arg(chosen.name()));
        applyStyleMutator([&](CellStyle &s) { s.textColor = chosen; });
    }
}

void MainWindow::commitFormulaBar() {
    const QModelIndex idx = m_table->currentIndex();
    if (!idx.isValid())
        return;
    m_wb.setCellInput(m_wb.activeSheetIndex(), idx.row(), idx.column(), m_formulaEdit->text(), true);
    m_model->notifyAllChanged();
    m_table->setCurrentIndex(m_model->index(std::min(idx.row() + 1, m_model->rowCount() - 1), idx.column()));
    m_table->setFocus();
    updateSelectionSummary();
    updateWindowTitle();
    refreshChartAndAi(true);
}

void MainWindow::jumpToAddress() {
    const auto addr = parseAddress(m_addrEdit->text());
    if (!addr.has_value()) {
        syncFormulaAndFormatFromSelection();
        return;
    }
    m_model->expandRowsIfNeeded(addr->row + 50);
    m_model->expandColsIfNeeded(addr->col + 10);
    const QModelIndex idx = m_model->index(addr->row, addr->col);
    m_table->setCurrentIndex(idx);
    m_table->scrollTo(idx);
    m_table->setFocus();
}

void MainWindow::copySelection(bool cut) {
    const CellRange rg = currentSelectionRange();
    const Sheet &sh = m_wb.activeSheet();
    QStringList lines;
    for (int r = rg.top; r <= rg.bottom; ++r) {
        QStringList cols;
        for (int c = rg.left; c <= rg.right; ++c) {
            const CellData *cd = sh.findCell(r, c);
            cols.push_back(cd ? (cd->isFormula() ? cd->rawInput : formatCellValue(cd->computed, CellStyle{})) : QString());
        }
        lines.push_back(cols.join(QLatin1Char('\t')));
    }
    QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    if (cut) {
        m_wb.clearRange(m_wb.activeSheetIndex(), rg, true);
        m_model->notifyAllChanged();
        updateWindowTitle();
    }
    showStatus(trs("status.copied"));
}

void MainWindow::pasteClipboard() {
    const QString text = QApplication::clipboard()->text();
    if (text.isEmpty())
        return;
    const QModelIndex cur = m_table->currentIndex();
    const int baseR = cur.isValid() ? cur.row() : 0;
    const int baseC = cur.isValid() ? cur.column() : 0;
    const QStringList lines = text.split(QLatin1Char('\n'));

    m_wb.pushUndoSnapshot();
    int maxR = baseR, maxC = baseC;
    for (int r = 0; r < lines.size(); ++r) {
        if (r == lines.size() - 1 && lines[r].isEmpty())
            continue;
        QString line = lines[r];
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        const QStringList cols = line.split(QLatin1Char('\t'));
        for (int c = 0; c < cols.size(); ++c) {
            m_wb.setCellInput(m_wb.activeSheetIndex(), baseR + r, baseC + c, cols[c], false);
            maxR = std::max(maxR, baseR + r);
            maxC = std::max(maxC, baseC + c);
        }
    }
    m_model->expandRowsIfNeeded(maxR + 10);
    m_model->expandColsIfNeeded(maxC + 5);
    m_model->notifyAllChanged();
    syncFormulaAndFormatFromSelection();
    updateSelectionSummary();
    updateWindowTitle();
    refreshChartAndAi(true);
    showStatus(trs("status.pasted"));
}

void MainWindow::deleteSelectionContents() {
    const auto ranges = allSelectedRanges();
    if (ranges.isEmpty())
        return;
    m_wb.pushUndoSnapshot();
    for (const auto &rg : ranges)
        m_wb.clearRange(m_wb.activeSheetIndex(), rg, false);
    m_model->notifyAllChanged();
    syncFormulaAndFormatFromSelection();
    updateSelectionSummary();
    updateWindowTitle();
    refreshChartAndAi(true);
}

void MainWindow::findNext(bool backward) {
    const QString q = m_findEdit->text().trimmed();
    if (q.isEmpty())
        return;
    if (m_findMatches.isEmpty()) {
        const Sheet &sh = m_wb.activeSheet();
        QVector<CellAddr> hits;
        for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
            const CellData &cd = it.value();
            const QString disp = formatCellValue(cd.computed, cd.style);
            if (cd.rawInput.contains(q, Qt::CaseInsensitive) ||
                disp.contains(q, Qt::CaseInsensitive)) {
                hits.push_back({keyRow(it.key()), keyCol(it.key())});
            }
        }
        std::sort(hits.begin(), hits.end(), [](const CellAddr &a, const CellAddr &b) {
            return (a.row != b.row) ? (a.row < b.row) : (a.col < b.col);
        });
        m_findMatches = std::move(hits);
        m_findCursor = -1;
    }
    if (m_findMatches.isEmpty()) {
        m_findCountLbl->setText(trs("find.not_found"));
        return;
    }
    if (backward)
        m_findCursor = (m_findCursor <= 0) ? (m_findMatches.size() - 1) : (m_findCursor - 1);
    else
        m_findCursor = (m_findCursor + 1) % m_findMatches.size();

    const CellAddr &hit = m_findMatches[m_findCursor];
    const QModelIndex idx = m_model->index(hit.row, hit.col);
    m_table->setCurrentIndex(idx);
    m_table->scrollTo(idx);
    m_findCountLbl->setText(trs("find.match_fmt").arg(m_findCursor + 1).arg(m_findMatches.size()));
}

void MainWindow::showGridContextMenu(const QPoint &pos) {
    QMenu menu(this);
    menu.addAction(I18n::instance().isRo() ? QStringLiteral("Copiază (TSV)") : QStringLiteral("Copy (TSV)"),
                   this, [this]() { copySelection(false); });
    menu.addAction(I18n::instance().isRo() ? QStringLiteral("Decupează") : QStringLiteral("Cut"),
                   this, [this]() { copySelection(true); });
    menu.addAction(I18n::instance().isRo() ? QStringLiteral("Lipește") : QStringLiteral("Paste"),
                   this, [this]() { pasteClipboard(); });
    menu.addAction(I18n::instance().isRo() ? QStringLiteral("Șterge conținut") : QStringLiteral("Clear Contents"),
                   this, [this]() { deleteSelectionContents(); });
    menu.addSeparator();
    menu.addAction(trs("fmt.ins_row_tip"), this, [this]() { m_insRowBtn->click(); });
    menu.addAction(trs("fmt.del_row_tip"), this, [this]() { m_delRowBtn->click(); });
    menu.addAction(trs("fmt.ins_col_tip"), this, [this]() { m_insColBtn->click(); });
    menu.addAction(trs("fmt.del_col_tip"), this, [this]() { m_delColBtn->click(); });
    menu.addSeparator();
    menu.addAction(trs("top.chart"), this, [this]() { showStudioPanel(0, true); });
    menu.addAction(trs("top.ai"), this, [this]() { showStudioPanel(1, true); m_aiPanel->runAnalysis(); });
    menu.exec(m_table->viewport()->mapToGlobal(pos));
}

void MainWindow::showStudioPanel(int tabIndex, bool visible) {
    m_studioTabs->setVisible(visible);
    if (visible) {
        m_studioTabs->setCurrentIndex(tabIndex);
        m_chartBtn->setChecked(tabIndex == 0);
        m_aiBtn->setChecked(tabIndex == 1);
        refreshChartAndAi(true);
        if (tabIndex == 1)
            m_aiPanel->runAnalysis();
    } else {
        m_chartBtn->setChecked(false);
        m_aiBtn->setChecked(false);
    }
}

void MainWindow::setChartType(ChartType t) {
    m_chartWidget->setChartType(t);
}

void MainWindow::refreshChartAndAi(bool autoRange) {
    const CellRange rg = currentSelectionRange();
    const bool hasMulti = (rg.bottom > rg.top && rg.right > rg.left);
    if (hasMulti && !autoRange) {
        m_chartWidget->updateFromRange(m_wb, m_wb.activeSheetIndex(), rg);
    } else {
        m_chartWidget->updateAuto(m_wb, m_wb.activeSheetIndex());
    }
    const QModelIndex idx = m_table->currentIndex();
    m_aiPanel->setContext(&m_wb,
                          CellAddr{idx.isValid() ? idx.row() : 0, idx.isValid() ? idx.column() : 0},
                          rg);
}

void MainWindow::openFile(const QString &path) {
    QString err;
    if (!io::loadWorkbook(path, m_wb, err)) {
        showStatus(trs("status.error").arg(err), 7000);
        QMessageBox::warning(this, trs("dlg.open_title"), err);
        return;
    }
    m_model->notifyAllChanged();
    applyColumnAndRowSizes();
    rebuildSheetTabs();
    m_table->setCurrentIndex(m_model->index(0, 0));
    syncFormulaAndFormatFromSelection();
    updateSelectionSummary();
    updateWindowTitle();
    refreshChartAndAi(true);
    showStatus(trs("status.opened").arg(path));
}

void MainWindow::saveFile(bool saveAs) {
    QString target = m_wb.filePath();
    if (target.isEmpty() || saveAs) {
        const QString def = target.isEmpty() ? QStringLiteral("registru.xlsx") : target;
        target = QFileDialog::getSaveFileName(this, trs("dlg.save_title"), def, trs("dlg.filter_save"));
        if (target.isEmpty())
            return;
        if (QFileInfo(target).suffix().isEmpty())
            target += QStringLiteral(".xlsx");
    }
    QString err;
    if (!io::saveWorkbook(target, m_wb, err)) {
        showStatus(trs("status.error").arg(err), 7000);
        QMessageBox::warning(this, trs("dlg.save_title"), err);
        return;
    }
    m_wb.setFilePath(target);
    m_wb.setDirty(false);
    updateWindowTitle();
    showStatus(trs("status.saved").arg(target));
}

void MainWindow::loadSampleTemplate(TemplateKind kind) {
    m_wb.loadTemplate(kind);
    m_model->notifyAllChanged();
    applyColumnAndRowSizes();
    rebuildSheetTabs();
    m_table->setCurrentIndex(m_model->index(2, 1));
    syncFormulaAndFormatFromSelection();
    updateSelectionSummary();
    updateWindowTitle();
    refreshChartAndAi(true);
    QString tName;
    switch (kind) {
    case TemplateKind::BudgetRON: tName = trs("fmt.tpl_budget"); break;
    case TemplateKind::InvoiceRO: tName = trs("fmt.tpl_invoice"); break;
    case TemplateKind::Inventory: tName = trs("fmt.tpl_inventory"); break;
    case TemplateKind::Grades:    tName = trs("fmt.tpl_grades"); break;
    }
    showStatus(trs("status.template_loaded").arg(tName));
}

void MainWindow::showStatus(const QString &msg, int timeoutMs) {
    Q_UNUSED(timeoutMs);
    m_statusMsgLbl->setText(msg);
}

bool MainWindow::confirmDiscardIfDirty() {
    if (!m_wb.isDirty())
        return true;
    const auto r = QMessageBox::question(this, trs("dlg.unsaved_title"), trs("dlg.unsaved_msg"),
                                         QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return r == QMessageBox::Yes;
}

void MainWindow::retranslate() {
    m_newBtn->setText(trs("top.new"));
    m_openBtn->setText(trs("top.open"));
    m_saveBtn->setText(trs("top.save"));
    m_pdfBtn->setText(trs("top.pdf"));
    m_pdfBtn->setToolTip(trs("top.pdf_tip"));
    m_undoBtn->setToolTip(trs("top.undo"));
    m_redoBtn->setToolTip(trs("top.redo"));
    m_chartBtn->setText(trs("top.chart"));
    m_aiBtn->setText(trs("top.ai"));
    m_langBtn->setText(I18n::instance().isRo() ? QStringLiteral("RO") : QStringLiteral("EN"));
    m_langBtn->setToolTip(trs("top.lang_tip"));

    m_fontCombo->setToolTip(trs("fmt.font_tip"));
    m_sizeSpin->setToolTip(trs("fmt.size_tip"));
    m_boldBtn->setToolTip(trs("fmt.bold_tip"));
    m_italicBtn->setToolTip(trs("fmt.italic_tip"));
    m_underlineBtn->setToolTip(trs("fmt.underline_tip"));
    m_fgColorBtn->setToolTip(trs("fmt.text_color_tip"));
    m_bgColorBtn->setToolTip(trs("fmt.bg_color_tip"));
    m_alignLBtn->setToolTip(trs("fmt.align_l_tip"));
    m_alignCBtn->setToolTip(trs("fmt.align_c_tip"));
    m_alignRBtn->setToolTip(trs("fmt.align_r_tip"));
    m_borderBtn->setToolTip(trs("fmt.borders_tip"));
    m_decMinusBtn->setToolTip(trs("fmt.dec_minus_tip"));
    m_decPlusBtn->setToolTip(trs("fmt.dec_plus_tip"));
    m_insRowBtn->setText(trs("fmt.ins_row"));
    m_delRowBtn->setText(trs("fmt.del_row"));
    m_insColBtn->setText(trs("fmt.ins_col"));
    m_delColBtn->setText(trs("fmt.del_col"));
    m_insRowBtn->setToolTip(trs("fmt.ins_row_tip"));
    m_delRowBtn->setToolTip(trs("fmt.del_row_tip"));
    m_insColBtn->setToolTip(trs("fmt.ins_col_tip"));
    m_delColBtn->setToolTip(trs("fmt.del_col_tip"));
    m_sortAzBtn->setText(trs("fmt.sort_az"));
    m_sortZaBtn->setText(trs("fmt.sort_za"));
    m_sortAzBtn->setToolTip(trs("fmt.sort_az_tip"));
    m_sortZaBtn->setToolTip(trs("fmt.sort_za_tip"));
    m_findBtn->setText(trs("fmt.find"));
    m_findBtn->setToolTip(trs("fmt.find_tip"));
    m_tplBtn->setText(trs("fmt.templates"));
    m_actBudget->setText(trs("fmt.tpl_budget"));
    m_actInvoice->setText(trs("fmt.tpl_invoice"));
    m_actInventory->setText(trs("fmt.tpl_inventory"));
    m_actGrades->setText(trs("fmt.tpl_grades"));

    m_syncingUi = true;
    const int curNf = m_numFmtCombo->currentIndex();
    m_numFmtCombo->setItemText(0, trs("num.general"));
    m_numFmtCombo->setItemText(1, trs("num.number"));
    m_numFmtCombo->setItemText(2, trs("num.ron"));
    m_numFmtCombo->setItemText(3, trs("num.eur"));
    m_numFmtCombo->setItemText(4, trs("num.gbp"));
    m_numFmtCombo->setItemText(5, trs("num.percent"));
    m_numFmtCombo->setItemText(6, trs("num.date"));
    m_numFmtCombo->setCurrentIndex(curNf);
    m_syncingUi = false;

    m_findEdit->setPlaceholderText(trs("find.placeholder"));
    m_findPrevBtn->setText(trs("find.prev"));
    m_findNextBtn->setText(trs("find.next"));
    m_findCloseBtn->setToolTip(trs("find.close"));

    m_addrEdit->setToolTip(trs("fx.addr_tip"));
    m_formulaEdit->setToolTip(trs("fx.input_tip"));
    m_formulaEdit->setPlaceholderText(trs("fx.placeholder"));
    m_addSheetBtn->setToolTip(trs("sheet.add_tip"));

    m_studioTabs->setTabText(0, trs("panel.chart_tab"));
    m_studioTabs->setTabText(1, trs("panel.ai_tab"));
    m_chartWidget->retranslate();
    m_aiPanel->retranslate();

    m_statusMsgLbl->setText(trs("status.ready"));
    updateSelectionSummary();
    updateWindowTitle();
    m_model->notifyAllChanged();
}

bool MainWindow::eventFilter(QObject *obj, QEvent *ev) {
    if (obj == m_table && ev->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_Delete || ke->key() == Qt::Key_Backspace) {
            if (!qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
                deleteSelectionContents();
                return true;
            }
        }
    }
    if (obj == m_formulaEdit && ev->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_Escape) {
            syncFormulaAndFormatFromSelection();
            m_table->setFocus();
            return true;
        }
    }
    if (ev->type() == QEvent::MouseButtonDblClick && obj->property("sheetIdx").isValid()) {
        const int sIdx = obj->property("sheetIdx").toInt();
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, trs("sheet.rename_title"), trs("sheet.rename_prompt"),
            QLineEdit::Normal, m_wb.sheet(sIdx).name, &ok);
        if (ok && m_wb.renameSheet(sIdx, name)) {
            rebuildSheetTabs();
            m_model->notifyAllChanged();
            updateWindowTitle();
        }
        return true;
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::closeEvent(QCloseEvent *ev) {
    if (confirmDiscardIfDirty())
        ev->accept();
    else
        ev->ignore();
}

} // namespace omagrid
