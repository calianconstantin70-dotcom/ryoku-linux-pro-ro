#include "doc_io.hpp"
#include "i18n.hpp"
#include "local_writing_ai.hpp"
#include "mainwindow.hpp"
#include "spellcheck.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QPixmap>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

int main(int argc, char *argv[]) {
    QElapsedTimer startupTimer;
    startupTimer.start();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OmaWord"));
    app.setOrganizationName(QStringLiteral("OmaTools"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("OmaWord — Native C++20 + Qt6 Word Processor Studio"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption langOpt(QStringLiteral("lang"), QStringLiteral("UI language: ro or en"), QStringLiteral("code"), QStringLiteral("ro"));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Render preview screenshot to path and exit"), QStringLiteral("path"));
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"), QStringLiteral("Run fast headless self-test and exit"));
    parser.addOption(langOpt);
    parser.addOption(shotOpt);
    parser.addOption(selfTestOpt);
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Optional document file to open"));
    parser.process(app);

    const QString langVal = parser.value(langOpt).trimmed().toLower();
    omaword::setCurrentLang(langVal == QStringLiteral("en") ? omaword::Lang::EN : omaword::Lang::RO);

    if (parser.isSet(selfTestOpt)) {
        QTextStream out(stdout);
        omaword::MainWindow win;
        win.loadRichSampleDocument();
        const auto stats = omaword::computeStats(win.canvas()->document());
        const auto outline = omaword::extractOutline(win.canvas()->document());

        QTemporaryDir tmp;
        const QString pdfPath = tmp.path() + QStringLiteral("/selftest.pdf");
        omaword::DocumentMeta testMeta;
        testMeta.title = QStringLiteral("SelfTest");
        testMeta.headerText = QStringLiteral("OmaWord SelfTest");
        testMeta.footerText = QStringLiteral("Pagina {page} din {pages}");
        testMeta.showPageNumbers = true;
        testMeta.showHeader = true;
        testMeta.showFooter = true;
        const auto pdfRes = omaword::exportDocumentToPdf(pdfPath, win.canvas()->document(), testMeta);
        const QString docxPath = tmp.path() + QStringLiteral("/selftest.docx");
        const auto docxRes = omaword::saveDocxNative(docxPath, win.canvas()->document(), omaword::DocumentMeta{});
        const auto corr = omaword::correctAndImproveText(QStringLiteral("romania are o  aplicatie rapida si buna"), true);
        const qint64 elapsed = startupTimer.elapsed();

        const bool ok = (stats.words > 20 && outline.size() >= 3 && pdfRes.ok && docxRes.ok && corr.totalFixes > 0);
        out << "OmaWord self-test: " << (ok ? "PASS" : "FAIL")
            << " | words=" << stats.words
            << " | outline=" << outline.size()
            << " | pdfBytes=" << QFileInfo(pdfPath).size()
            << " | docxBytes=" << QFileInfo(docxPath).size()
            << " | aiFixes=" << corr.totalFixes
            << " | startupMs=" << elapsed << "\n";
        return ok ? 0 : 1;
    }

    omaword::MainWindow win;
    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty() && QFileInfo::exists(args.first())) {
        win.openFile(args.first());
    } else if (parser.isSet(shotOpt)) {
        win.loadRichSampleDocument();
    }

    win.show();
    const qint64 startupMs = startupTimer.elapsed();

    if (parser.isSet(shotOpt)) {
        const QString outPath = parser.value(shotOpt);
        QTimer::singleShot(180, &app, [&win, &app, outPath, startupMs]() {
            QDir().mkpath(QFileInfo(outPath).absolutePath());
            QPixmap pm = win.grab();
            const bool saved = pm.save(outPath, "PNG");
            QTextStream(stdout) << "Screenshot " << (saved ? "saved" : "FAILED")
                                << ": " << outPath << " (" << pm.width() << "x" << pm.height()
                                << ", startupMs=" << startupMs << ")\n";
            app.exit(saved ? 0 : 2);
        });
    }

    return app.exec();
}
