#include "doc_io.hpp"
#include "doc_model.hpp"
#include "i18n.hpp"
#include "local_writing_ai.hpp"
#include "mainwindow.hpp"
#include "spellcheck.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>
#include <QtTest/QtTest>

using namespace omaword;

class OmaWordTests : public QObject {
    Q_OBJECT

private slots:
    void testFormattingOutlineAndStats() {
        QTextDocument doc;
        QTextCursor c(&doc);
        c.insertText(QStringLiteral("Capitolul Unu"));
        applyParagraphStyle(c, ParagraphStyle::Heading1, PaperTheme::Light);
        c.insertBlock();
        c.insertText(QStringLiteral("Subcapitol"));
        applyParagraphStyle(c, ParagraphStyle::Heading2, PaperTheme::Light);
        c.insertBlock();
        c.insertText(QStringLiteral("Secțiune minoră"));
        applyParagraphStyle(c, ParagraphStyle::Heading3, PaperTheme::Light);
        c.insertBlock();
        applyParagraphStyle(c, ParagraphStyle::Normal, PaperTheme::Light);

        QTextCharFormat boldFmt;
        boldFmt.setFontWeight(QFont::Bold);
        boldFmt.setFontItalic(true);
        c.insertText(QStringLiteral("Text important de testare."), boldFmt);

        c.insertBlock();
        QTextList *list = c.createList(QTextListFormat::ListDisc);
        c.insertText(QStringLiteral("Element unu"));
        c.insertBlock();
        c.insertText(QStringLiteral("Element doi"));
        QVERIFY(list != nullptr);
        QCOMPARE(list->count(), 2);

        const auto outline = extractOutline(&doc);
        QCOMPARE(outline.size(), 3);
        QCOMPARE(outline[0].level, 1);
        QCOMPARE(outline[0].text, QStringLiteral("Capitolul Unu"));
        QCOMPARE(outline[1].level, 2);
        QCOMPARE(outline[2].level, 3);

        const DocumentStats st = computeStats(&doc);
        QVERIFY(st.words >= 12);
        QVERIFY(st.characters > 40);
        QVERIFY(st.paragraphs >= 5);
        QVERIFY(st.pages >= 1);
        QVERIFY(st.readingMinutes >= 1);
    }

    void testTableImageAndHeaderFooter() {
        SpellChecker checker;
        PageCanvasHost host(&checker);
        PageCanvas *ed = host.editor();

        ed->insertStyledTable(3, 4, true, 6, QColor(QStringLiteral("#334155")), QColor(QStringLiteral("#1E3A8A")));
        bool foundTable = false;
        for (auto it = ed->document()->rootFrame()->begin(); !it.atEnd(); ++it) {
            if (auto *tbl = qobject_cast<QTextTable *>(it.currentFrame())) {
                foundTable = true;
                QCOMPARE(tbl->rows(), 3);
                QCOMPARE(tbl->columns(), 4);
            }
        }
        QVERIFY(foundTable);

        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString imgPath = tmp.path() + QStringLiteral("/sample.png");
        QImage img(160, 100, QImage::Format_ARGB32);
        img.fill(QColor(QStringLiteral("#4F8CFF")));
        QVERIFY(img.save(imgPath, "PNG"));

        QTextCursor endCur(ed->document());
        endCur.movePosition(QTextCursor::End);
        ed->setTextCursor(endCur);
        ed->insertImageFromPath(imgPath, 120, 75);

        int w = 0, h = 0;
        QVERIFY(ed->hasImageAtCursor(nullptr, &w, &h));
        QCOMPARE(w, 120);
        QCOMPARE(h, 75);
        QVERIFY(ed->resizeImageAtCursor(200, 125));
        QVERIFY(ed->hasImageAtCursor(nullptr, &w, &h));
        QCOMPARE(w, 200);
        QCOMPARE(h, 125);

        setCurrentLang(Lang::RO);
        const QString expanded = expandHeaderFooter(QStringLiteral("Raport · Pagina {page} din {pages} · {title}"), 2, 5, QStringLiteral("Test"));
        QCOMPARE(expanded, QStringLiteral("Raport · Pagina 2 din 5 · Test"));
    }

    void testRomanianSpellcheckAndDiacritics() {
        SpellChecker checker;
        const QString sample = QStringLiteral("romania are o  aplicatie rapida si este este buna");
        const auto issues = checker.checkText(sample, true);
        QVERIFY(issues.size() >= 4);

        bool foundDiac = false, foundDoubleSpace = false, foundRepeat = false;
        for (const auto &iss : issues) {
            if (iss.kind == SpellIssueKind::Diacritic && iss.original == QStringLiteral("romania")) {
                foundDiac = true;
                QVERIFY(iss.suggestions.contains(QStringLiteral("România")));
            }
            if (iss.kind == SpellIssueKind::DoubleSpace) foundDoubleSpace = true;
            if (iss.kind == SpellIssueKind::RepeatedWord) foundRepeat = true;
        }
        QVERIFY(foundDiac);
        QVERIFY(foundDoubleSpace);
        QVERIFY(foundRepeat);

        const QStringList sug = checker.suggestionsForWord(QStringLiteral("aplicatie"), true);
        QVERIFY(sug.contains(QStringLiteral("aplicație")));

        const QStringList enSug = checker.suggestionsForWord(QStringLiteral("recieve"), false);
        QVERIFY(enSug.contains(QStringLiteral("receive")));

        // English text should NOT flag "in" as Romanian diacritic
        const auto enIssues = checker.checkText(QStringLiteral("This document is in English."), false);
        for (const auto &ei : enIssues) {
            QVERIFY(ei.original != QStringLiteral("in"));
        }

        // User dictionary
        checker.addUserWord(QStringLiteral("OmaWordCustomTerm"));
        QVERIFY(checker.isUserWord(QStringLiteral("omawordcustomterm")));
    }

    void testImportExportRoundTripAllFormats() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        QTextDocument src;
        QTextCursor c(&src);
        c.insertText(QStringLiteral("Titlu Raport"));
        applyParagraphStyle(c, ParagraphStyle::Heading1, PaperTheme::Light);
        c.insertBlock();
        applyParagraphStyle(c, ParagraphStyle::Normal, PaperTheme::Light);
        QTextCharFormat bfmt;
        bfmt.setFontWeight(QFont::Bold);
        c.insertText(QStringLiteral("Text aldin "), bfmt);
        QTextCharFormat ifmt;
        ifmt.setFontItalic(true);
        c.insertText(QStringLiteral("și cursiv în România."), ifmt);
        c.insertBlock();

        QTextTableFormat tf;
        tf.setBorder(1);
        QTextTable *tbl = c.insertTable(2, 2, tf);
        tbl->cellAt(0, 0).firstCursorPosition().insertText(QStringLiteral("Cheie"));
        tbl->cellAt(0, 1).firstCursorPosition().insertText(QStringLiteral("Valoare"));
        tbl->cellAt(1, 0).firstCursorPosition().insertText(QStringLiteral("Versiune"));
        tbl->cellAt(1, 1).firstCursorPosition().insertText(QStringLiteral("1.0"));

        DocumentMeta meta;
        meta.title = QStringLiteral("Raport Test");
        meta.headerText = QStringLiteral("Antet Test {date}");
        meta.footerText = QStringLiteral("Pagina {page} din {pages}");
        meta.showHeader = true;
        meta.showFooter = true;
        meta.showPageNumbers = true;

        // 1. TXT
        const QString txtPath = tmp.path() + QStringLiteral("/doc.txt");
        QVERIFY(saveDocumentToFile(txtPath, &src, meta).ok);
        QTextDocument dstTxt;
        DocumentMeta metaTxt;
        QVERIFY(loadDocumentFromFile(txtPath, &dstTxt, metaTxt).ok);
        QVERIFY(dstTxt.toPlainText().contains(QStringLiteral("Titlu Raport")));
        QVERIFY(dstTxt.toPlainText().contains(QStringLiteral("România")));

        // 2. Markdown
        const QString mdPath = tmp.path() + QStringLiteral("/doc.md");
        QVERIFY(saveDocumentToFile(mdPath, &src, meta).ok);
        QTextDocument dstMd;
        DocumentMeta metaMd;
        QVERIFY(loadDocumentFromFile(mdPath, &dstMd, metaMd).ok);
        QVERIFY(dstMd.toPlainText().contains(QStringLiteral("Titlu Raport")));
        QVERIFY(dstMd.toPlainText().contains(QStringLiteral("Text aldin")));

        // 3. HTML (preserves header/footer metadata + table)
        const QString htmlPath = tmp.path() + QStringLiteral("/doc.html");
        QVERIFY(saveDocumentToFile(htmlPath, &src, meta).ok);
        QTextDocument dstHtml;
        DocumentMeta metaHtml;
        QVERIFY(loadDocumentFromFile(htmlPath, &dstHtml, metaHtml).ok);
        QVERIFY(dstHtml.toPlainText().contains(QStringLiteral("România")));
        QVERIFY(metaHtml.headerText.contains(QStringLiteral("Antet Test")));
        QVERIFY(metaHtml.footerText.contains(QStringLiteral("Pagina {page} din {pages}")));

        // 4. DOCX native round-trip (headings, bold/italic, table, header/footer)
        const QString docxPath = tmp.path() + QStringLiteral("/doc.docx");
        QVERIFY(saveDocxNative(docxPath, &src, meta).ok);
        QVERIFY(QFileInfo(docxPath).size() > 500);
        QTextDocument dstDocx;
        DocumentMeta metaDocx;
        QVERIFY(loadDocxNative(docxPath, &dstDocx, metaDocx).ok);
        QVERIFY(dstDocx.toPlainText().contains(QStringLiteral("Titlu Raport")));
        QVERIFY(dstDocx.toPlainText().contains(QStringLiteral("Valoare")));
        QVERIFY(metaDocx.headerText.contains(QStringLiteral("Antet Test")));
        QVERIFY(metaDocx.footerText.contains(QStringLiteral("{page}")));
        const auto docxOutline = extractOutline(&dstDocx);
        QCOMPARE(docxOutline.size(), 1);
        QCOMPARE(docxOutline[0].text, QStringLiteral("Titlu Raport"));

        // 5. ODT round-trip
        const QString odtPath = tmp.path() + QStringLiteral("/doc.odt");
        QVERIFY(saveDocumentToFile(odtPath, &src, meta).ok);
        QVERIFY(QFileInfo(odtPath).size() > 500);
        QTextDocument dstOdt;
        DocumentMeta metaOdt;
        QVERIFY(loadDocumentFromFile(odtPath, &dstOdt, metaOdt).ok);
        QVERIFY(dstOdt.toPlainText().contains(QStringLiteral("Titlu Raport")));

        // 6. PDF export (non-empty > 1KB starting with %PDF)
        const QString pdfPath = tmp.path() + QStringLiteral("/doc.pdf");
        const IoResult pdfRes = exportDocumentToPdf(pdfPath, &src, meta);
        QVERIFY(pdfRes.ok);
        QFile pdfFile(pdfPath);
        QVERIFY(pdfFile.open(QIODevice::ReadOnly));
        const QByteArray bytes = pdfFile.readAll();
        QVERIFY(bytes.size() > 1024);
        QVERIFY(bytes.startsWith("%PDF"));
    }

    void testLocalAiAssistant() {
        setCurrentLang(Lang::RO);

        // 1. Correct & improve text
        const CorrectionResult corr = correctAndImproveText(
            QStringLiteral("romania are o  aplicatie rapida si si buna ,pentru documentatie."), true);
        QVERIFY(corr.totalFixes >= 5);
        QVERIFY(corr.correctedText.contains(QStringLiteral("România")));
        QVERIFY(corr.correctedText.contains(QStringLiteral("aplicație")));
        QVERIFY(corr.correctedText.contains(QStringLiteral("documentație")));
        QVERIFY(!corr.correctedText.contains(QStringLiteral("si si")));
        QVERIFY(!corr.correctedText.contains(QStringLiteral("  ")));

        // 2. Template generator
        TemplateRequest req;
        req.type = DocTemplateType::CerereOficiala;
        req.topic = QStringLiteral("Aprobare echipament");
        req.recipient = QStringLiteral("Domnule Director");
        req.sender = QStringLiteral("Andrei");
        req.keyPoints = QStringLiteral("Stație grafică rapidă\nMonitor calibrat");
        req.useRomanian = true;
        const QString tplHtml = generateTemplateHtml(req);
        QVERIFY(tplHtml.contains(QStringLiteral("Cerere oficială")));
        QVERIFY(tplHtml.contains(QStringLiteral("Aprobare echipament")));
        QVERIFY(tplHtml.contains(QStringLiteral("Stație grafică rapidă")));

        // 3. Offline translation RO <-> EN
        const QString en = translateDocumentText(
            QStringLiteral("Bună ziua, acest document este un raport executiv complet pentru echipă."),
            TranslateDirection::RoToEn);
        QVERIFY(en.contains(QStringLiteral("Good day"), Qt::CaseInsensitive));
        QVERIFY(en.contains(QStringLiteral("executive report"), Qt::CaseInsensitive));

        const QString ro = translateDocumentText(
            QStringLiteral("This report is important for the team and project."),
            TranslateDirection::EnToRo);
        QVERIFY(ro.contains(QStringLiteral("raport"), Qt::CaseInsensitive));
        QVERIFY(ro.contains(QStringLiteral("proiect"), Qt::CaseInsensitive));

        // 4. Extractive summary
        const QString longText = QStringLiteral(
            "OmaWord este un procesor de text nativ dezvoltat în C++20 și Qt6 pentru performanță maximă. "
            "Platforma oferă pornire instantanee și interfață curată în stil Dark Studio fără elemente inutile. "
            "Utilizatorii pot importa și exporta documente DOCX, ODT, HTML, Markdown și PDF A4 cu antet și subsol. "
            "Motorul de verificare ortografică pentru limba română funcționează complet offline cu dicționar integrat. "
            "Asistentul local poate corecta textul, genera cereri oficiale și rezuma rapoarte complexe instantaneu.");
        const SummaryResult sum = summarizeDocumentText(longText, 3);
        QVERIFY(sum.originalWords > 50);
        QCOMPARE(sum.keyBullets.size(), 3);
        QVERIFY(sum.summaryWords > 0 && sum.summaryWords < sum.originalWords);
    }

    void testStartupSpeedAndLanguageToggle() {
        QElapsedTimer timer;
        timer.start();
        MainWindow win;
        win.loadRichSampleDocument();
        win.setLanguage(Lang::EN);
        win.setLanguage(Lang::RO);
        const qint64 ms = timer.elapsed();
        QVERIFY(ms < 1500);
        QVERIFY(win.windowTitle().contains(QStringLiteral("OmaWord")));
        QCOMPARE(extractOutline(win.canvas()->document()).size(), 5);
    }
};

QTEST_MAIN(OmaWordTests)
#include "omaword_tests.moc"
