#pragma once

#include "workbook.hpp"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTextBrowser>
#include <QWidget>

namespace omagrid {

struct OmarchyStatus {
    bool binaryFound = false;
    QString binaryPath;
    QString summary;
};

struct GeneratedFormula {
    bool ok = false;
    QString formula;
    QString explanation;
};

class LocalAiEngine {
public:
    static OmarchyStatus detectOmarchyModels();
    static GeneratedFormula generateFormula(const QString &prompt,
                                            const Workbook &wb,
                                            int sheetIdx,
                                            const CellAddr &activeAddr,
                                            Lang lang);
    static QString analyzeTableHtml(const Workbook &wb,
                                    int sheetIdx,
                                    const CellRange &selection,
                                    bool useSelection,
                                    Lang lang);
};

class LocalAiPanel : public QWidget {
    Q_OBJECT
public:
    explicit LocalAiPanel(QWidget *parent = nullptr);

    void setContext(Workbook *wb, CellAddr activeAddr, CellRange selection);
    void retranslate();
    void runAnalysis();

signals:
    void insertFormulaRequested(const QString &formula);

private:
    void refreshBadge();
    void onGenerateClicked();

    Workbook *m_wb = nullptr;
    CellAddr m_activeAddr{0, 0};
    CellRange m_selection{0, 0, 0, 0};
    OmarchyStatus m_omarchy;
    QString m_lastFormula;

    QLabel *m_badgeLbl = nullptr;
    QLabel *m_statusLbl = nullptr;
    QLabel *m_genTitle = nullptr;
    QLineEdit *m_promptEdit = nullptr;
    QPushButton *m_genBtn = nullptr;
    QLabel *m_resultLbl = nullptr;
    QPushButton *m_insertBtn = nullptr;
    QLabel *m_anTitle = nullptr;
    QPushButton *m_anBtn = nullptr;
    QTextBrowser *m_reportView = nullptr;
};

} // namespace omagrid
