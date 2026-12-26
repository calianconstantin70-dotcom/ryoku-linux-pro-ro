#pragma once

#include "chart_widget.hpp"
#include "local_ai.hpp"
#include "sheet_model.hpp"
#include "workbook.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableView>
#include <QToolButton>

namespace omagrid {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void openFile(const QString &path);
    void saveFile(bool saveAs = false);
    void loadSampleTemplate(TemplateKind kind);
    void showStudioPanel(int tabIndex, bool visible = true);
    void setChartType(ChartType t);
    Workbook &workbook() { return m_wb; }
    SheetModel *model() { return m_model; }

    void retranslate();

protected:
    void closeEvent(QCloseEvent *ev) override;
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    void buildUi();
    void buildTopBar(QVBoxLayout *outer);
    void buildFormatBar(QVBoxLayout *outer);
    void buildFindBar(QVBoxLayout *outer);
    void buildFormulaBar(QVBoxLayout *outer);
    void buildSheetBar(QVBoxLayout *outer);
    void setupShortcuts();

    void rebuildSheetTabs();
    void applyColumnAndRowSizes();
    void syncFormulaAndFormatFromSelection();
    void updateSelectionSummary();
    void updateWindowTitle();
    CellRange currentSelectionRange() const;
    QVector<CellRange> allSelectedRanges() const;

    void copySelection(bool cut = false);
    void pasteClipboard();
    void deleteSelectionContents();
    void commitFormulaBar();
    void jumpToAddress();
    void findNext(bool backward = false);
    void showGridContextMenu(const QPoint &pos);
    void showSheetContextMenu(int sheetIdx, const QPoint &globalPos);
    void showStatus(const QString &msg, int timeoutMs = 4500);
    bool confirmDiscardIfDirty();
    void applyStyleMutator(const std::function<void(CellStyle &)> &fn);
    void pickColor(bool isBg);
    void refreshChartAndAi(bool autoRange = false);

    Workbook m_wb;
    SheetModel *m_model = nullptr;

    // Top bar widgets
    QToolButton *m_newBtn = nullptr;
    QToolButton *m_openBtn = nullptr;
    QToolButton *m_saveBtn = nullptr;
    QToolButton *m_pdfBtn = nullptr;
    QToolButton *m_undoBtn = nullptr;
    QToolButton *m_redoBtn = nullptr;
    QToolButton *m_chartBtn = nullptr;
    QToolButton *m_aiBtn = nullptr;
    QPushButton *m_langBtn = nullptr;

    // Format bar widgets
    QComboBox *m_fontCombo = nullptr;
    QSpinBox *m_sizeSpin = nullptr;
    QToolButton *m_boldBtn = nullptr;
    QToolButton *m_italicBtn = nullptr;
    QToolButton *m_underlineBtn = nullptr;
    QToolButton *m_fgColorBtn = nullptr;
    QToolButton *m_bgColorBtn = nullptr;
    QToolButton *m_alignLBtn = nullptr;
    QToolButton *m_alignCBtn = nullptr;
    QToolButton *m_alignRBtn = nullptr;
    QToolButton *m_borderBtn = nullptr;
    QComboBox *m_numFmtCombo = nullptr;
    QToolButton *m_decMinusBtn = nullptr;
    QToolButton *m_decPlusBtn = nullptr;
    QToolButton *m_insRowBtn = nullptr;
    QToolButton *m_delRowBtn = nullptr;
    QToolButton *m_insColBtn = nullptr;
    QToolButton *m_delColBtn = nullptr;
    QToolButton *m_sortAzBtn = nullptr;
    QToolButton *m_sortZaBtn = nullptr;
    QToolButton *m_findBtn = nullptr;
    QToolButton *m_tplBtn = nullptr;
    QMenu *m_tplMenu = nullptr;
    QAction *m_actBudget = nullptr;
    QAction *m_actInvoice = nullptr;
    QAction *m_actInventory = nullptr;
    QAction *m_actGrades = nullptr;

    // Find bar
    QWidget *m_findBar = nullptr;
    QLineEdit *m_findEdit = nullptr;
    QLabel *m_findCountLbl = nullptr;
    QToolButton *m_findPrevBtn = nullptr;
    QToolButton *m_findNextBtn = nullptr;
    QToolButton *m_findCloseBtn = nullptr;
    QVector<CellAddr> m_findMatches;
    int m_findCursor = -1;

    // Formula bar
    QLineEdit *m_addrEdit = nullptr;
    QLineEdit *m_formulaEdit = nullptr;

    // Main area
    QSplitter *m_splitter = nullptr;
    QTableView *m_table = nullptr;
    QTabWidget *m_studioTabs = nullptr;
    ChartWidget *m_chartWidget = nullptr;
    LocalAiPanel *m_aiPanel = nullptr;

    // Bottom sheet tabs
    QHBoxLayout *m_sheetTabsLayout = nullptr;
    QToolButton *m_addSheetBtn = nullptr;

    // Status bar
    QLabel *m_statusMsgLbl = nullptr;
    QLabel *m_statsLbl = nullptr;

    bool m_syncingUi = false;
    QColor m_lastFgColor{QStringLiteral("#4F8CFF")};
    QColor m_lastBgColor{QStringLiteral("#182233")};
};

} // namespace omagrid
