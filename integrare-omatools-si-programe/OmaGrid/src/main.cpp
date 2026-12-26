#include "i18n.hpp"
#include "io_formats.hpp"
#include "local_ai.hpp"
#include "mainwindow.hpp"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QIcon>
#include <QTemporaryDir>

#include <cstdio>

namespace {

int runSelfTest() {
    using namespace omagrid;
    QElapsedTimer t;
    t.start();

    Workbook wb;
    wb.loadTemplate(TemplateKind::BudgetRON);
    // Check cross-sheet formula =Economii!C6 (24500+7200+11800 = 43500)
    const CellData *cs = wb.sheet(0).findCell(14, 1);
    if (!cs || !std::holds_alternative<double>(cs->computed) ||
        std::abs(std::get<double>(cs->computed) - 43500.0) > 1e-6) {
        std::fprintf(stderr, "SELF_TEST_FAIL: cross-sheet formula mismatch\n");
        return 2;
    }

    QTemporaryDir tmp;
    const QString xlsx = tmp.path() + QStringLiteral("/test.xlsx");
    const QString pdf = tmp.path() + QStringLiteral("/test.pdf");
    QString err;
    if (!io::saveXlsx(xlsx, wb, err)) {
        std::fprintf(stderr, "SELF_TEST_FAIL: saveXlsx: %s\n", err.toUtf8().constData());
        return 3;
    }
    Workbook wb2;
    if (!io::loadXlsx(xlsx, wb2, err) || wb2.sheetCount() != 2) {
        std::fprintf(stderr, "SELF_TEST_FAIL: loadXlsx: %s\n", err.toUtf8().constData());
        return 4;
    }
    if (!io::exportPdf(pdf, wb, 0, err) || QFileInfo(pdf).size() < 1024) {
        std::fprintf(stderr, "SELF_TEST_FAIL: exportPdf: %s\n", err.toUtf8().constData());
        return 5;
    }

    const auto ai = LocalAiEngine::generateFormula(QStringLiteral("suma coloanei B"), wb, 0, {10, 1}, Lang::RO);
    if (!ai.ok || !ai.formula.startsWith(QStringLiteral("=SUM("))) {
        std::fprintf(stderr, "SELF_TEST_FAIL: local AI formula gen\n");
        return 6;
    }

    MainWindow win;
    win.show();
    QApplication::processEvents();
    const qint64 bootMs = t.elapsed();
    std::printf("OMAGRID_SELF_TEST_OK boot_ms=%lld sheets=%d xlsx_bytes=%lld pdf_bytes=%lld ai=%s\n",
                static_cast<long long>(bootMs),
                wb2.sheetCount(),
                static_cast<long long>(QFileInfo(xlsx).size()),
                static_cast<long long>(QFileInfo(pdf).size()),
                ai.formula.toUtf8().constData());
    return 0;
}

} // namespace

int main(int argc, char *argv[]) {
    QElapsedTimer startupTimer;
    startupTimer.start();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OmaGrid"));
    app.setApplicationVersion(QStringLiteral(OMAGRID_VERSION_STR));
    app.setOrganizationName(QStringLiteral("OmaTools"));

#ifdef OMAGRID_ASSETS_DIR
    const QString iconPath = QStringLiteral(OMAGRID_ASSETS_DIR "/omagrid.svg");
    if (QFileInfo::exists(iconPath))
        app.setWindowIcon(QIcon(iconPath));
#endif

    // Default to 100% Romanian
    omagrid::I18n::instance().setLang(omagrid::Lang::RO);

    bool selfTest = false;
    QString screenshotPath;
    QString fileArg;
    QString sampleArg;

    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString &a = args[i];
        if (a == QStringLiteral("--self-test")) {
            selfTest = true;
        } else if (a == QStringLiteral("--lang") && i + 1 < args.size()) {
            const QString l = args[++i].toLower();
            omagrid::I18n::instance().setLang(l == QStringLiteral("en") ? omagrid::Lang::EN : omagrid::Lang::RO);
        } else if (a == QStringLiteral("--screenshot") && i + 1 < args.size()) {
            screenshotPath = args[++i];
        } else if (a == QStringLiteral("--sample") && i + 1 < args.size()) {
            sampleArg = args[++i].toLower();
        } else if (!a.startsWith(QLatin1Char('-')) && fileArg.isEmpty()) {
            fileArg = a;
        }
    }

    if (selfTest)
        return runSelfTest();

    omagrid::MainWindow win;
    if (!sampleArg.isEmpty()) {
        if (sampleArg == QStringLiteral("invoice"))
            win.loadSampleTemplate(omagrid::TemplateKind::InvoiceRO);
        else if (sampleArg == QStringLiteral("inventory"))
            win.loadSampleTemplate(omagrid::TemplateKind::Inventory);
        else if (sampleArg == QStringLiteral("grades"))
            win.loadSampleTemplate(omagrid::TemplateKind::Grades);
        else
            win.loadSampleTemplate(omagrid::TemplateKind::BudgetRON);
    } else if (!fileArg.isEmpty()) {
        win.openFile(fileArg);
    }

    if (!screenshotPath.isEmpty()) {
        win.showStudioPanel(0, true);
        win.setChartType(omagrid::ChartType::Bar);
        win.resize(1340, 780);
        win.show();
        QApplication::processEvents();
        QApplication::processEvents();
        QDir().mkpath(QFileInfo(screenshotPath).absolutePath());
        const bool saved = win.grab().save(screenshotPath, "PNG");
        const qint64 elapsed = startupTimer.elapsed();
        std::printf("OMAGRID_SCREENSHOT saved=%d path=%s boot_ms=%lld\n",
                    saved ? 1 : 0,
                    screenshotPath.toUtf8().constData(),
                    static_cast<long long>(elapsed));
        return saved ? 0 : 1;
    }

    win.show();
    QApplication::processEvents();
    const qint64 elapsed = startupTimer.elapsed();
    if (qEnvironmentVariableIsSet("OMAGRID_PRINT_BOOT")) {
        std::printf("OMAGRID_BOOT_MS=%lld\n", static_cast<long long>(elapsed));
        std::fflush(stdout);
    }
    return app.exec();
}
