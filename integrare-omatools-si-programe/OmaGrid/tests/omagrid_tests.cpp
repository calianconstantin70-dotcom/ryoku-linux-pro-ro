#include "chart_widget.hpp"
#include "formula_engine.hpp"
#include "i18n.hpp"
#include "io_formats.hpp"
#include "local_ai.hpp"
#include "mainwindow.hpp"
#include "workbook.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

using namespace omagrid;

static double numVal(const Workbook &wb, int sh, int r, int c) {
    const CellData *cd = wb.sheet(sh).findCell(r, c);
    if (!cd || !std::holds_alternative<double>(cd->computed))
        return std::numeric_limits<double>::quiet_NaN();
    return std::get<double>(cd->computed);
}

static QString strVal(const Workbook &wb, int sh, int r, int c) {
    const CellData *cd = wb.sheet(sh).findCell(r, c);
    if (!cd || !std::holds_alternative<QString>(cd->computed))
        return {};
    return std::get<QString>(cd->computed);
}

static CellError errVal(const Workbook &wb, int sh, int r, int c) {
    const CellData *cd = wb.sheet(sh).findCell(r, c);
    if (!cd || !std::holds_alternative<CellError>(cd->computed))
        return CellError::None;
    return std::get<CellError>(cd->computed);
}

class OmaGridTests : public QObject {
    Q_OBJECT

private slots:
    void testArithmeticAndPrecedence() {
        Workbook wb;
        wb.setCellInput(0, 0, 0, QStringLiteral("=2+3*4"));
        wb.setCellInput(0, 1, 0, QStringLiteral("=(2+3)*4"));
        wb.setCellInput(0, 2, 0, QStringLiteral("=2^3^2"));     // right-assoc: 2^9 = 512
        wb.setCellInput(0, 3, 0, QStringLiteral("=-5+12/4"));   // -2
        wb.setCellInput(0, 4, 0, QStringLiteral("=10>=10"));
        wb.setCellInput(0, 5, 0, QStringLiteral("=\"Ana\"&\" \"&\"RO\""));
        QCOMPARE(numVal(wb, 0, 0, 0), 14.0);
        QCOMPARE(numVal(wb, 0, 1, 0), 20.0);
        QCOMPARE(numVal(wb, 0, 2, 0), 512.0);
        QCOMPARE(numVal(wb, 0, 3, 0), -2.0);
        const CellData *cmp = wb.sheet(0).findCell(4, 0);
        QVERIFY(cmp && std::holds_alternative<bool>(cmp->computed) && std::get<bool>(cmp->computed));
        QCOMPARE(strVal(wb, 0, 5, 0), QStringLiteral("Ana RO"));
    }

    void testFunctionsAndRanges() {
        Workbook wb;
        wb.setCellInput(0, 0, 0, QStringLiteral("10"));
        wb.setCellInput(0, 1, 0, QStringLiteral("20"));
        wb.setCellInput(0, 2, 0, QStringLiteral("30"));
        wb.setCellInput(0, 3, 0, QStringLiteral("40"));
        wb.setCellInput(0, 4, 0, QStringLiteral("text"));
        wb.setCellInput(0, 0, 1, QStringLiteral("=SUM(A1:A4)"));
        wb.setCellInput(0, 1, 1, QStringLiteral("=AVERAGE(A1:A4)"));
        wb.setCellInput(0, 2, 1, QStringLiteral("=MIN(A1:A4)"));
        wb.setCellInput(0, 3, 1, QStringLiteral("=MAX(A1:A4)"));
        wb.setCellInput(0, 4, 1, QStringLiteral("=COUNT(A1:A5)"));
        wb.setCellInput(0, 5, 1, QStringLiteral("=COUNTA(A1:A5)"));
        wb.setCellInput(0, 6, 1, QStringLiteral("=IF(B1>50,\"Mare\",\"Mic\")"));
        wb.setCellInput(0, 7, 1, QStringLiteral("=ROUND(10/3,2)"));
        wb.setCellInput(0, 8, 1, QStringLiteral("=ABS(-42)"));
        wb.setCellInput(0, 9, 1, QStringLiteral("=SQRT(81)"));
        wb.setCellInput(0, 10, 1, QStringLiteral("=POWER(3,4)"));
        wb.setCellInput(0, 11, 1, QStringLiteral("=MEDIAN(A1:A4)"));
        wb.setCellInput(0, 12, 1, QStringLiteral("=PRODUCT(A1:A3)"));
        wb.setCellInput(0, 13, 1, QStringLiteral("=UPPER(\"românia\")"));
        wb.setCellInput(0, 14, 1, QStringLiteral("=LOWER(\"OMAGRID\")"));
        wb.setCellInput(0, 15, 1, QStringLiteral("=LEN(\"OmaGrid\")"));
        wb.setCellInput(0, 16, 1, QStringLiteral("=CONCAT(\"Oma\",\"Grid\")"));
        wb.setCellInput(0, 17, 1, QStringLiteral("=TODAY()"));

        QCOMPARE(numVal(wb, 0, 0, 1), 100.0);
        QCOMPARE(numVal(wb, 0, 1, 1), 25.0);
        QCOMPARE(numVal(wb, 0, 2, 1), 10.0);
        QCOMPARE(numVal(wb, 0, 3, 1), 40.0);
        QCOMPARE(numVal(wb, 0, 4, 1), 4.0);
        QCOMPARE(numVal(wb, 0, 5, 1), 5.0);
        QCOMPARE(strVal(wb, 0, 6, 1), QStringLiteral("Mare"));
        QVERIFY(std::abs(numVal(wb, 0, 7, 1) - 3.33) < 1e-6);
        QCOMPARE(numVal(wb, 0, 8, 1), 42.0);
        QCOMPARE(numVal(wb, 0, 9, 1), 9.0);
        QCOMPARE(numVal(wb, 0, 10, 1), 81.0);
        QCOMPARE(numVal(wb, 0, 11, 1), 25.0);
        QCOMPARE(numVal(wb, 0, 12, 1), 6000.0);
        QCOMPARE(strVal(wb, 0, 13, 1), QStringLiteral("ROMÂNIA"));
        QCOMPARE(strVal(wb, 0, 14, 1), QStringLiteral("omagrid"));
        QCOMPARE(numVal(wb, 0, 15, 1), 7.0);
        QCOMPARE(strVal(wb, 0, 16, 1), QStringLiteral("OmaGrid"));
        QVERIFY(numVal(wb, 0, 17, 1) > 40000.0);
    }

    void testCrossSheetAndErrors() {
        Workbook wb;
        wb.resetNew(QStringLiteral("Foaie1"));
        wb.addSheet(QStringLiteral("Foaie2"));
        wb.setCellInput(1, 0, 0, QStringLiteral("150"));
        wb.setCellInput(1, 1, 0, QStringLiteral("250"));
        wb.setCellInput(0, 0, 0, QStringLiteral("=SUM(Foaie2!A1:A2)"));
        QCOMPARE(numVal(wb, 0, 0, 0), 400.0);

        // Live recalc when source sheet updates
        wb.setCellInput(1, 0, 0, QStringLiteral("350"));
        QCOMPARE(numVal(wb, 0, 0, 0), 600.0);

        // Rename Foaie2 and verify cross-sheet ref auto-updates
        QVERIFY(wb.renameSheet(1, QStringLiteral("Date2")));
        QCOMPARE(numVal(wb, 0, 0, 0), 600.0);

        // #DIV/0!, #CIRC!, #REF!, #NAME?
        wb.setCellInput(0, 2, 0, QStringLiteral("=10/0"));
        QCOMPARE(errVal(wb, 0, 2, 0), CellError::DivZero);

        wb.setCellInput(0, 3, 0, QStringLiteral("=B4"));
        wb.setCellInput(0, 3, 1, QStringLiteral("=A4"));
        QCOMPARE(errVal(wb, 0, 3, 0), CellError::Circ);
        QCOMPARE(errVal(wb, 0, 3, 1), CellError::Circ);

        wb.setCellInput(0, 4, 0, QStringLiteral("=LipsaFoaie!A1"));
        QCOMPARE(errVal(wb, 0, 4, 0), CellError::Ref);

        wb.setCellInput(0, 5, 0, QStringLiteral("=NUEXISTA(1)"));
        QCOMPARE(errVal(wb, 0, 5, 0), CellError::Name);
    }

    void testFormattingAndSheetOps() {
        I18n::instance().setLang(Lang::RO);
        CellStyle st;
        st.numFmt = NumberFormat::CurrencyRON;
        st.decimals = 2;
        QCOMPARE(formatCellValue(1234.5, st), QStringLiteral("1 234.50 RON"));

        st.numFmt = NumberFormat::CurrencyEUR;
        QCOMPARE(formatCellValue(99.0, st), QStringLiteral("99.00 €"));

        st.numFmt = NumberFormat::CurrencyGBP;
        QCOMPARE(formatCellValue(50.25, st), QStringLiteral("£50.25"));

        st.numFmt = NumberFormat::Percent;
        st.decimals = 1;
        QCOMPARE(formatCellValue(0.256, st), QStringLiteral("25.6%"));

        st.numFmt = NumberFormat::Date;
        QCOMPARE(formatCellValue(dateToExcelSerial(QDate(2026, 12, 26)), st), QStringLiteral("2026-12-26"));

        // Undo / Redo + Duplicate / Delete sheet + Sort
        Workbook wb;
        wb.resetNew(QStringLiteral("Test"));
        wb.setCellInput(0, 0, 0, QStringLiteral("Nume"));
        wb.setCellInput(0, 1, 0, QStringLiteral("Zebra"));
        wb.setCellInput(0, 2, 0, QStringLiteral("Alfa"));
        wb.sortByColumn(0, 0, true, 0);
        QCOMPARE(strVal(wb, 0, 1, 0), QStringLiteral("Alfa"));
        QVERIFY(wb.undo());
        QCOMPARE(strVal(wb, 0, 1, 0), QStringLiteral("Zebra"));
        QVERIFY(wb.redo());
        QCOMPARE(strVal(wb, 0, 1, 0), QStringLiteral("Alfa"));

        const int dupIdx = wb.duplicateSheet(0);
        QCOMPARE(wb.sheetCount(), 2);
        QVERIFY(wb.deleteSheet(dupIdx));
        QCOMPARE(wb.sheetCount(), 1);
    }

    void testCsvRoundTrip() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString csvPath = tmp.path() + QStringLiteral("/date.csv");

        Workbook wb;
        wb.setCellInput(0, 0, 0, QStringLiteral("Produs"));
        wb.setCellInput(0, 0, 1, QStringLiteral("Preț"));
        wb.setCellInput(0, 1, 0, QStringLiteral("Monitor, 4K \"Pro\""));
        wb.setCellInput(0, 1, 1, QStringLiteral("3290"));

        QString err;
        QVERIFY2(io::saveCsv(csvPath, wb, 0, err, QLatin1Char(';')), qPrintable(err));

        Workbook wb2;
        QVERIFY2(io::loadCsv(csvPath, wb2, err), qPrintable(err));
        QCOMPARE(strVal(wb2, 0, 1, 0), QStringLiteral("Monitor, 4K \"Pro\""));
        QCOMPARE(numVal(wb2, 0, 1, 1), 3290.0);
    }

    void testXlsxRoundTrip() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString xlsxPath = tmp.path() + QStringLiteral("/buget.xlsx");

        Workbook wb;
        wb.loadTemplate(TemplateKind::BudgetRON);
        const double origTotal = numVal(wb, 0, 10, 1);
        const double origSavings = numVal(wb, 0, 14, 1);

        QString err;
        QVERIFY2(io::saveXlsx(xlsxPath, wb, err), qPrintable(err));
        QVERIFY(QFileInfo(xlsxPath).size() > 1500);

        Workbook wb2;
        QVERIFY2(io::loadXlsx(xlsxPath, wb2, err), qPrintable(err));
        QCOMPARE(wb2.sheetCount(), 2);
        QCOMPARE(wb2.sheet(0).name, QStringLiteral("Buget"));
        QCOMPARE(wb2.sheet(1).name, QStringLiteral("Economii"));
        // Verify formula string preserved
        QCOMPARE(wb2.sheet(0).findCell(10, 1)->rawInput, QStringLiteral("=SUM(B3:B10)"));
        // Verify style preserved (bold + RON format)
        QVERIFY(wb2.sheet(0).findCell(10, 1)->style.bold);
        QCOMPARE(wb2.sheet(0).findCell(10, 1)->style.numFmt, NumberFormat::CurrencyRON);
        // Verify recalculated totals match exactly
        QCOMPARE(numVal(wb2, 0, 10, 1), origTotal);
        QCOMPARE(numVal(wb2, 0, 14, 1), origSavings);
    }

    void testOdsRoundTrip() {
        if (!io::isLibreOfficeAvailable())
            QSKIP("LibreOffice not installed");
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString odsPath = tmp.path() + QStringLiteral("/test_ods.ods");

        Workbook wb;
        wb.loadTemplate(TemplateKind::InvoiceRO);
        const double expectedTotal = numVal(wb, 0, 9, 3);

        QString err;
        QVERIFY2(io::saveOds(odsPath, wb, err), qPrintable(err));
        QVERIFY(QFileInfo(odsPath).size() > 1000);

        Workbook wb2;
        QVERIFY2(io::loadOds(odsPath, wb2, err), qPrintable(err));
        QVERIFY(std::abs(numVal(wb2, 0, 9, 3) - expectedTotal) < 0.05);
    }

    void testPdfExport() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString pdfPath = tmp.path() + QStringLiteral("/buget.pdf");

        Workbook wb;
        wb.loadTemplate(TemplateKind::BudgetRON);
        QString err;
        QVERIFY2(io::exportPdf(pdfPath, wb, 0, err), qPrintable(err));

        QFile f(pdfPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.size() > 1024);
        QVERIFY(f.read(4) == QByteArrayLiteral("%PDF"));
    }

    void testLocalAiEngine() {
        Workbook wb;
        wb.loadTemplate(TemplateKind::BudgetRON);

        const auto f1 = LocalAiEngine::generateFormula(QStringLiteral("suma coloanei B"), wb, 0, {10, 1}, Lang::RO);
        QVERIFY(f1.ok && f1.formula.startsWith(QStringLiteral("=SUM(B")));

        const auto f2 = LocalAiEngine::generateFormula(QStringLiteral("media B3:B10"), wb, 0, {10, 1}, Lang::RO);
        QVERIFY(f2.ok && f2.formula == QStringLiteral("=AVERAGE(B3:B10)"));

        const auto f3 = LocalAiEngine::generateFormula(QStringLiteral("maximul din C"), wb, 0, {10, 2}, Lang::RO);
        QVERIFY(f3.ok && f3.formula.startsWith(QStringLiteral("=MAX(C")));

        const auto f4 = LocalAiEngine::generateFormula(QStringLiteral("dacă B2 > 100 atunci Mare altfel Mic"), wb, 0, {1, 5}, Lang::RO);
        QVERIFY(f4.ok && f4.formula == QStringLiteral("=IF(B2>100,\"Mare\",\"Mic\")"));

        const auto f5 = LocalAiEngine::generateFormula(QStringLiteral("numără celulele din A2:A50"), wb, 0, {0, 0}, Lang::RO);
        QVERIFY(f5.ok && f5.formula == QStringLiteral("=COUNTA(A2:A50)"));

        const QString report = LocalAiEngine::analyzeTableHtml(wb, 0, {0, 0, 10, 5}, false, Lang::RO);
        QVERIFY(report.contains(QStringLiteral("RON")));
        QVERIFY(report.contains(QStringLiteral("Top 3")));
    }

    void testChartRenderingAndStartup() {
        QElapsedTimer t;
        t.start();
        MainWindow win;
        win.show();
        QApplication::processEvents();
        const qint64 bootMs = t.elapsed();
        QVERIFY2(bootMs < 1500, qPrintable(QStringLiteral("Startup too slow: %1ms").arg(bootMs)));

        ChartWidget cw;
        cw.updateAuto(win.workbook(), 0);
        for (auto ct : {ChartType::Bar, ChartType::Line, ChartType::Pie}) {
            cw.setChartType(ct);
            const QPixmap pm = cw.renderToPixmap(QSize(480, 320));
            QVERIFY(!pm.isNull());
            QVERIFY(pm.width() == 480 && pm.height() == 320);
        }

        // Verify live RO -> EN toggle updates UI instantly
        I18n::instance().setLang(Lang::EN);
        QVERIFY(win.windowTitle().contains(QStringLiteral("Spreadsheet Studio")));
        I18n::instance().setLang(Lang::RO);
        QVERIFY(win.windowTitle().contains(QStringLiteral("Calcul Tabelar")));
    }
};

QTEST_MAIN(OmaGridTests)
#include "omagrid_tests.moc"
