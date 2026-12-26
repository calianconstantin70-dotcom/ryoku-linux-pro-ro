#include "doc_io.hpp"
#include "i18n.hpp"

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPrinter>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextList>
#include <QTextStream>
#include <QTextTable>
#include <QTextTableCell>
#include <QTextTableFormat>
#include <QAbstractTextDocumentLayout>
#include <QJsonDocument>
#include <QJsonObject>

#include <pugixml.hpp>
#include <zip.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>

namespace omaword {

namespace {

bool addZipEntry(zip_t *za, const char *name, const QByteArray &data) {
    if (!za) return false;
    void *buf = malloc(static_cast<size_t>(std::max<qsizetype>(1, data.size())));
    if (!buf) return false;
    if (!data.isEmpty()) {
        memcpy(buf, data.constData(), static_cast<size_t>(data.size()));
    }
    zip_source_t *src = zip_source_buffer(za, buf, static_cast<zip_uint64_t>(data.size()), 1);
    if (!src) {
        free(buf);
        return false;
    }
    if (zip_file_add(za, name, src, ZIP_FL_OVERWRITE | ZIP_FL_ENC_UTF_8) < 0) {
        zip_source_free(src);
        return false;
    }
    return true;
}

bool readZipEntry(zip_t *za, const char *name, QByteArray &out) {
    zip_stat_t st;
    if (zip_stat(za, name, 0, &st) != 0)
        return false;
    zip_file_t *zf = zip_fopen(za, name, 0);
    if (!zf)
        return false;
    out.resize(static_cast<qsizetype>(st.size));
    zip_int64_t total = 0;
    while (total < static_cast<zip_int64_t>(st.size)) {
        const zip_int64_t n = zip_fread(zf, out.data() + total, static_cast<zip_uint64_t>(st.size - total));
        if (n <= 0) {
            zip_fclose(zf);
            return false;
        }
        total += n;
    }
    zip_fclose(zf);
    return true;
}

QString alignToDocx(Qt::Alignment a) {
    if (a & Qt::AlignCenter) return QStringLiteral("center");
    if (a & Qt::AlignRight) return QStringLiteral("right");
    if (a & Qt::AlignJustify) return QStringLiteral("both");
    return QStringLiteral("left");
}

Qt::Alignment docxToAlign(const QString &v) {
    if (v == QStringLiteral("center")) return Qt::AlignCenter;
    if (v == QStringLiteral("right")) return Qt::AlignRight;
    if (v == QStringLiteral("both") || v == QStringLiteral("distribute")) return Qt::AlignJustify;
    return Qt::AlignLeft;
}

QByteArray xmlToBytes(const pugi::xml_document &xml) {
    struct BufferWriter : pugi::xml_writer {
        QByteArray buf;
        void write(const void *data, size_t size) override {
            buf.append(static_cast<const char *>(data), static_cast<qsizetype>(size));
        }
    } writer;
    xml.save(writer, "", pugi::format_raw, pugi::encoding_utf8);
    return writer.buf;
}

void appendParagraphToDocx(pugi::xml_node &parent, const QTextBlock &block) {
    pugi::xml_node p = parent.append_child("w:p");
    pugi::xml_node pPr = p.append_child("w:pPr");

    const QTextBlockFormat bf = block.blockFormat();
    const int hLevel = bf.headingLevel();
    if (hLevel >= 1 && hLevel <= 3) {
        pugi::xml_node pStyle = pPr.append_child("w:pStyle");
        pStyle.append_attribute("w:val") = QStringLiteral("Heading%1").arg(hLevel).toUtf8().constData();
    }

    if (auto *list = block.textList()) {
        const auto style = list->format().style();
        const bool numbered = (style == QTextListFormat::ListDecimal ||
                               style == QTextListFormat::ListLowerAlpha ||
                               style == QTextListFormat::ListUpperAlpha ||
                               style == QTextListFormat::ListLowerRoman ||
                               style == QTextListFormat::ListUpperRoman);
        pugi::xml_node numPr = pPr.append_child("w:numPr");
        numPr.append_child("w:ilvl").append_attribute("w:val") = "0";
        numPr.append_child("w:numId").append_attribute("w:val") = numbered ? "2" : "1";
    }

    const QString jcVal = alignToDocx(bf.alignment());
    if (jcVal != QStringLiteral("left")) {
        pPr.append_child("w:jc").append_attribute("w:val") = jcVal.toUtf8().constData();
    }

    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment frag = it.fragment();
        if (!frag.isValid()) continue;
        const QString txt = frag.text();
        if (txt.isEmpty() || txt == QString(QChar::ObjectReplacementCharacter)) continue;

        const QTextCharFormat cf = frag.charFormat();
        pugi::xml_node r = p.append_child("w:r");
        pugi::xml_node rPr = r.append_child("w:rPr");

        if (cf.fontWeight() >= QFont::Bold) {
            rPr.append_child("w:b");
        }
        if (cf.fontItalic()) {
            rPr.append_child("w:i");
        }
        if (cf.fontUnderline()) {
            rPr.append_child("w:u").append_attribute("w:val") = "single";
        }
        if (cf.fontStrikeOut()) {
            rPr.append_child("w:strike");
        }
        if (cf.fontPointSize() > 0) {
            const int halfPts = static_cast<int>(std::round(cf.fontPointSize() * 2.0));
            rPr.append_child("w:sz").append_attribute("w:val") = QString::number(halfPts).toUtf8().constData();
        }
        const QString fam = cf.fontFamilies().toStringList().value(0);
        if (!fam.isEmpty()) {
            pugi::xml_node rf = rPr.append_child("w:rFonts");
            rf.append_attribute("w:ascii") = fam.toUtf8().constData();
            rf.append_attribute("w:hAnsi") = fam.toUtf8().constData();
            rf.append_attribute("w:cs") = fam.toUtf8().constData();
        }
        if (cf.hasProperty(QTextFormat::ForegroundBrush)) {
            const QColor col = cf.foreground().color();
            if (col.isValid()) {
                const QString hex = col.name().mid(1).toUpper();
                rPr.append_child("w:color").append_attribute("w:val") = hex.toUtf8().constData();
            }
        }
        if (cf.hasProperty(QTextFormat::BackgroundBrush)) {
            const QColor bg = cf.background().color();
            if (bg.isValid() && bg.alpha() > 0 && bg != Qt::transparent) {
                const QString hex = bg.name().mid(1).toUpper();
                pugi::xml_node shd = rPr.append_child("w:shd");
                shd.append_attribute("w:val") = "clear";
                shd.append_attribute("w:fill") = hex.toUtf8().constData();
            }
        }

        // Preserve tabs/newlines inside fragment
        const QStringList lines = txt.split(QChar::LineSeparator);
        for (int li = 0; li < lines.size(); ++li) {
            if (li > 0) r.append_child("w:br");
            pugi::xml_node t = r.append_child("w:t");
            t.append_attribute("xml:space") = "preserve";
            t.text().set(lines[li].toUtf8().constData());
        }
    }
}

void appendHeaderFooterXml(pugi::xml_document &doc, const char *rootTag, const QString &text) {
    auto decl = doc.prepend_child(pugi::node_declaration);
    decl.append_attribute("version") = "1.0";
    decl.append_attribute("encoding") = "UTF-8";
    decl.append_attribute("standalone") = "yes";

    pugi::xml_node root = doc.append_child(rootTag);
    root.append_attribute("xmlns:w") = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
    pugi::xml_node p = root.append_child("w:p");
    p.append_child("w:pPr").append_child("w:jc").append_attribute("w:val") = "center";

    // Split on {page} and {pages} placeholders to emit real OOXML fields
    static const QRegularExpression tokRe(QStringLiteral(R"(\{(page|pages)\})"));
    qsizetype last = 0;
    auto it = tokRe.globalMatch(text);
    auto addRunText = [&p](const QString &chunk) {
        if (chunk.isEmpty()) return;
        pugi::xml_node r = p.append_child("w:r");
        pugi::xml_node t = r.append_child("w:t");
        t.append_attribute("xml:space") = "preserve";
        t.text().set(chunk.toUtf8().constData());
    };
    auto addField = [&p](const char *instr) {
        pugi::xml_node r1 = p.append_child("w:r");
        r1.append_child("w:fldChar").append_attribute("w:fldCharType") = "begin";
        pugi::xml_node r2 = p.append_child("w:r");
        pugi::xml_node itx = r2.append_child("w:instrText");
        itx.append_attribute("xml:space") = "preserve";
        itx.text().set(instr);
        pugi::xml_node r3 = p.append_child("w:r");
        r3.append_child("w:fldChar").append_attribute("w:fldCharType") = "end";
    };

    while (it.hasNext()) {
        const auto m = it.next();
        addRunText(text.mid(last, m.capturedStart() - last));
        const QString tok = m.captured(1);
        addField(tok == QStringLiteral("page") ? " PAGE " : " NUMPAGES ");
        last = m.capturedEnd();
    }
    addRunText(text.mid(last));
}

QString extractHeaderFooterFromXml(const QByteArray &xmlBytes) {
    pugi::xml_document xdoc;
    if (!xdoc.load_buffer(xmlBytes.constData(), static_cast<size_t>(xmlBytes.size())))
        return {};
    QString out;
    for (pugi::xml_node p : xdoc.first_child().children("w:p")) {
        if (!out.isEmpty()) out += QLatin1Char(' ');
        for (pugi::xml_node r : p.children("w:r")) {
            for (pugi::xml_node ch : r.children()) {
                const QString name = QString::fromLatin1(ch.name());
                if (name == QStringLiteral("w:t")) {
                    out += QString::fromUtf8(ch.child_value());
                } else if (name == QStringLiteral("w:instrText")) {
                    const QString instr = QString::fromUtf8(ch.child_value()).trimmed().toUpper();
                    if (instr == QStringLiteral("PAGE")) out += QStringLiteral("{page}");
                    else if (instr == QStringLiteral("NUMPAGES")) out += QStringLiteral("{pages}");
                }
            }
        }
    }
    return out.trimmed();
}

void readDocxParagraphIntoCursor(pugi::xml_node p, QTextCursor &cursor, PaperTheme paperTheme,
                                 QTextList *&activeList, int &activeNumId, bool &firstBlock) {
    if (!firstBlock) {
        cursor.insertBlock();
    }
    firstBlock = false;

    const pugi::xml_node pPr = p.child("w:pPr");
    ParagraphStyle pStyle = ParagraphStyle::Normal;
    int listNumId = 0;
    Qt::Alignment align = Qt::AlignLeft;

    if (pPr) {
        const QString styleVal = QString::fromUtf8(pPr.child("w:pStyle").attribute("w:val").value()).toLower();
        if (styleVal == QStringLiteral("heading1") || styleVal == QStringLiteral("heading 1") || styleVal == QStringLiteral("titlu1"))
            pStyle = ParagraphStyle::Heading1;
        else if (styleVal == QStringLiteral("heading2") || styleVal == QStringLiteral("heading 2") || styleVal == QStringLiteral("titlu2"))
            pStyle = ParagraphStyle::Heading2;
        else if (styleVal == QStringLiteral("heading3") || styleVal == QStringLiteral("heading 3") || styleVal == QStringLiteral("titlu3"))
            pStyle = ParagraphStyle::Heading3;
        else if (styleVal == QStringLiteral("quote") || styleVal == QStringLiteral("intensequote"))
            pStyle = ParagraphStyle::Quote;

        if (const auto jc = pPr.child("w:jc")) {
            align = docxToAlign(QString::fromUtf8(jc.attribute("w:val").value()));
        }
        if (const auto numPr = pPr.child("w:numPr")) {
            listNumId = numPr.child("w:numId").attribute("w:val").as_int(0);
        }
    }

    QTextBlockFormat bf;
    bf.setAlignment(align);
    bf.setHeadingLevel(pStyle == ParagraphStyle::Heading1 ? 1 :
                       pStyle == ParagraphStyle::Heading2 ? 2 :
                       pStyle == ParagraphStyle::Heading3 ? 3 : 0);
    if (pStyle == ParagraphStyle::Heading1) {
        bf.setTopMargin(16); bf.setBottomMargin(6);
    } else if (pStyle == ParagraphStyle::Heading2) {
        bf.setTopMargin(13); bf.setBottomMargin(5);
    } else if (pStyle == ParagraphStyle::Heading3) {
        bf.setTopMargin(10); bf.setBottomMargin(4);
    } else {
        bf.setTopMargin(0); bf.setBottomMargin(6);
    }
    cursor.setBlockFormat(bf);

    if (listNumId > 0) {
        if (!activeList || activeNumId != listNumId) {
            QTextListFormat lf;
            lf.setStyle(listNumId == 2 ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
            activeList = cursor.createList(lf);
            activeNumId = listNumId;
        } else {
            activeList->add(cursor.block());
        }
    } else {
        activeList = nullptr;
        activeNumId = 0;
    }

    const QColor defaultFg = paperTextColor(paperTheme);
    const double defaultPt = (pStyle == ParagraphStyle::Heading1) ? 22.0 :
                             (pStyle == ParagraphStyle::Heading2) ? 16.0 :
                             (pStyle == ParagraphStyle::Heading3) ? 13.0 : 11.0;

    for (pugi::xml_node r : p.children("w:r")) {
        QTextCharFormat cf;
        cf.setFontFamilies({QStringLiteral("Inter")});
        cf.setFontPointSize(defaultPt);
        cf.setForeground(defaultFg);
        if (pStyle == ParagraphStyle::Heading1 || pStyle == ParagraphStyle::Heading2 || pStyle == ParagraphStyle::Heading3) {
            cf.setFontWeight(QFont::Bold);
        }

        if (const auto rPr = r.child("w:rPr")) {
            if (rPr.child("w:b")) cf.setFontWeight(QFont::Bold);
            if (rPr.child("w:i")) cf.setFontItalic(true);
            if (rPr.child("w:u")) cf.setFontUnderline(true);
            if (rPr.child("w:strike")) cf.setFontStrikeOut(true);
            if (const auto sz = rPr.child("w:sz")) {
                const int halfPts = sz.attribute("w:val").as_int(0);
                if (halfPts > 0) cf.setFontPointSize(halfPts / 2.0);
            }
            if (const auto rf = rPr.child("w:rFonts")) {
                const QString fam = QString::fromUtf8(rf.attribute("w:ascii").value());
                if (!fam.isEmpty()) cf.setFontFamilies({fam});
            }
            if (const auto col = rPr.child("w:color")) {
                const QString hex = QString::fromUtf8(col.attribute("w:val").value());
                if (hex.size() == 6 && hex != QStringLiteral("auto")) {
                    const QColor qc(QLatin1Char('#') + hex);
                    if (qc.isValid()) cf.setForeground(qc);
                }
            }
        }

        QString runText;
        for (pugi::xml_node ch : r.children()) {
            const QString n = QString::fromLatin1(ch.name());
            if (n == QStringLiteral("w:t")) runText += QString::fromUtf8(ch.child_value());
            else if (n == QStringLiteral("w:tab")) runText += QLatin1Char('\t');
            else if (n == QStringLiteral("w:br")) runText += QChar::LineSeparator;
        }
        if (!runText.isEmpty()) {
            cursor.insertText(runText, cf);
        }
    }
}

IoResult writeFallbackOdt(const QString &path, const QTextDocument *doc, const DocumentMeta &meta) {
    int err = 0;
    zip_t *za = zip_open(path.toLocal8Bit().constData(), ZIP_CREATE | ZIP_TRUNCATE, &err);
    if (!za) {
        return {false, i18n("Nu s-a putut crea fișierul ODT.", "Could not create ODT file.")};
    }

    // mimetype MUST be first
    const QByteArray mime = "application/vnd.oasis.opendocument.text";
    addZipEntry(za, "mimetype", mime);

    pugi::xml_document contentDoc;
    auto decl = contentDoc.prepend_child(pugi::node_declaration);
    decl.append_attribute("version") = "1.0";
    decl.append_attribute("encoding") = "UTF-8";

    auto root = contentDoc.append_child("office:document-content");
    root.append_attribute("xmlns:office") = "urn:oasis:names:tc:opendocument:xmlns:office:1.0";
    root.append_attribute("xmlns:text") = "urn:oasis:names:tc:opendocument:xmlns:text:1.0";
    root.append_attribute("xmlns:table") = "urn:oasis:names:tc:opendocument:xmlns:table:1.0";
    root.append_attribute("office:version") = "1.2";
    auto textNode = root.append_child("office:body").append_child("office:text");

    if (!meta.headerText.isEmpty()) {
        auto hp = textNode.append_child("text:p");
        hp.append_attribute("text:style-name") = "OmaHeader";
        hp.text().set(meta.headerText.toUtf8().constData());
    }

    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const int hl = b.blockFormat().headingLevel();
        if (hl >= 1 && hl <= 3) {
            auto h = textNode.append_child("text:h");
            h.append_attribute("text:outline-level") = QString::number(hl).toUtf8().constData();
            h.text().set(b.text().toUtf8().constData());
        } else {
            auto p = textNode.append_child("text:p");
            p.text().set(b.text().toUtf8().constData());
        }
    }

    const QByteArray manifest =
        R"(<?xml version="1.0" encoding="UTF-8"?>)"
        R"(<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.2">)"
        R"(<manifest:file-entry manifest:full-path="/" manifest:media-type="application/vnd.oasis.opendocument.text"/>)"
        R"(<manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>)"
        R"(</manifest:manifest>)";

    addZipEntry(za, "content.xml", xmlToBytes(contentDoc));
    addZipEntry(za, "META-INF/manifest.xml", manifest);

    if (zip_close(za) != 0) {
        return {false, i18n("Eroare la închiderea arhivei ODT.", "Error closing ODT archive.")};
    }
    return {true, {}};
}

IoResult readFallbackOdt(const QString &path, QTextDocument *doc, DocumentMeta &meta, PaperTheme paperTheme) {
    int err = 0;
    zip_t *za = zip_open(path.toLocal8Bit().constData(), ZIP_RDONLY, &err);
    if (!za) {
        return {false, i18n("Nu s-a putut deschide fișierul ODT.", "Could not open ODT file.")};
    }
    QByteArray contentXml;
    const bool got = readZipEntry(za, "content.xml", contentXml);
    zip_close(za);
    if (!got) {
        return {false, i18n("Lipsește content.xml din arhiva ODT.", "Missing content.xml in ODT archive.")};
    }
    pugi::xml_document xdoc;
    if (!xdoc.load_buffer(contentXml.constData(), static_cast<size_t>(contentXml.size()))) {
        return {false, i18n("Fișierul ODT are XML invalid.", "Invalid XML inside ODT file.")};
    }
    doc->clear();
    QTextCursor c(doc);
    bool first = true;
    const auto textNode = xdoc.child("office:document-content").child("office:body").child("office:text");
    for (pugi::xml_node n : textNode.children()) {
        const QString name = QString::fromLatin1(n.name());
        if (name == QStringLiteral("text:h") || name == QStringLiteral("text:p")) {
            QString line;
            std::function<void(pugi::xml_node)> collectText = [&](pugi::xml_node node) {
                for (pugi::xml_node ch : node.children()) {
                    if (ch.type() == pugi::node_pcdata) line += QString::fromUtf8(ch.value());
                    else collectText(ch);
                }
            };
            collectText(n);
            if (!first) c.insertBlock();
            first = false;
            ParagraphStyle st = ParagraphStyle::Normal;
            if (name == QStringLiteral("text:h")) {
                const int lvl = n.attribute("text:outline-level").as_int(1);
                if (lvl == 1) st = ParagraphStyle::Heading1;
                else if (lvl == 2) st = ParagraphStyle::Heading2;
                else st = ParagraphStyle::Heading3;
            }
            c.insertText(line);
            applyParagraphStyle(c, st, paperTheme);
        }
    }
    Q_UNUSED(meta);
    return {true, {}};
}

} // namespace

DocFormat detectFormatFromPath(const QString &path) {
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("txt") || ext == QStringLiteral("text")) return DocFormat::PlainText;
    if (ext == QStringLiteral("md") || ext == QStringLiteral("markdown")) return DocFormat::Markdown;
    if (ext == QStringLiteral("html") || ext == QStringLiteral("htm")) return DocFormat::Html;
    if (ext == QStringLiteral("docx")) return DocFormat::Docx;
    if (ext == QStringLiteral("odt")) return DocFormat::Odt;
    if (ext == QStringLiteral("pdf")) return DocFormat::Pdf;
    return DocFormat::Unknown;
}

QString fileOpenFilter() {
    if (currentLang() == Lang::RO) {
        return QStringLiteral(
            "Toate documentele suportate (*.docx *.odt *.html *.htm *.md *.txt);;"
            "Microsoft Word (*.docx);;OpenDocument (*.odt);;HTML (*.html *.htm);;"
            "Markdown (*.md);;Text simplu (*.txt);;Toate fișierele (*)");
    }
    return QStringLiteral(
        "All supported documents (*.docx *.odt *.html *.htm *.md *.txt);;"
        "Microsoft Word (*.docx);;OpenDocument (*.odt);;HTML (*.html *.htm);;"
        "Markdown (*.md);;Plain Text (*.txt);;All files (*)");
}

QString fileSaveFilter() {
    if (currentLang() == Lang::RO) {
        return QStringLiteral(
            "Microsoft Word (*.docx);;OpenDocument (*.odt);;HTML (*.html);;"
            "Markdown (*.md);;Text simplu (*.txt);;Document PDF (*.pdf)");
    }
    return QStringLiteral(
        "Microsoft Word (*.docx);;OpenDocument (*.odt);;HTML (*.html);;"
        "Markdown (*.md);;Plain Text (*.txt);;PDF Document (*.pdf)");
}

QString serializeDocumentToRichHtml(const QTextDocument *doc, const DocumentMeta &meta) {
    QString html = doc->toHtml();
    QJsonObject obj;
    obj.insert(QStringLiteral("title"), meta.title);
    obj.insert(QStringLiteral("author"), meta.author);
    obj.insert(QStringLiteral("headerText"), meta.headerText);
    obj.insert(QStringLiteral("footerText"), meta.footerText);
    obj.insert(QStringLiteral("showHeader"), meta.showHeader);
    obj.insert(QStringLiteral("showFooter"), meta.showFooter);
    obj.insert(QStringLiteral("showPageNumbers"), meta.showPageNumbers);
    const QString json = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    const QString comment = QStringLiteral("<!-- OMAWORD_META:%1 -->\n").arg(json);
    return comment + html;
}

void parseRichHtmlMeta(const QString &html, DocumentMeta &meta) {
    static const QRegularExpression re(QStringLiteral(R"(<!--\s*OMAWORD_META:(\{.*?\})\s*-->)"));
    const auto m = re.match(html);
    if (!m.hasMatch()) return;
    const QJsonDocument jd = QJsonDocument::fromJson(m.captured(1).toUtf8());
    if (!jd.isObject()) return;
    const QJsonObject obj = jd.object();
    meta.title = obj.value(QStringLiteral("title")).toString();
    meta.author = obj.value(QStringLiteral("author")).toString();
    meta.headerText = obj.value(QStringLiteral("headerText")).toString();
    meta.footerText = obj.value(QStringLiteral("footerText")).toString();
    meta.showHeader = obj.value(QStringLiteral("showHeader")).toBool(!meta.headerText.isEmpty());
    meta.showFooter = obj.value(QStringLiteral("showFooter")).toBool(!meta.footerText.isEmpty());
    meta.showPageNumbers = obj.value(QStringLiteral("showPageNumbers")).toBool(true);
}

IoResult saveDocxNative(const QString &path, const QTextDocument *doc, const DocumentMeta &meta) {
    if (!doc) return {false, i18n("Document invalid.", "Invalid document.")};

    int err = 0;
    zip_t *za = zip_open(path.toLocal8Bit().constData(), ZIP_CREATE | ZIP_TRUNCATE, &err);
    if (!za) {
        return {false, i18n("Nu s-a putut crea arhiva DOCX.", "Could not create DOCX archive.")};
    }

    const bool hasHeader = meta.showHeader || !meta.headerText.trimmed().isEmpty();
    const bool hasFooter = meta.showFooter || !meta.footerText.trimmed().isEmpty() || meta.showPageNumbers;
    const QString footerContent = meta.footerText.trimmed().isEmpty() && meta.showPageNumbers
        ? (currentLang() == Lang::RO ? QStringLiteral("Pagina {page} din {pages}") : QStringLiteral("Page {page} of {pages}"))
        : meta.footerText;

    // [Content_Types].xml
    QString ct = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "<Override PartName=\"/word/numbering.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml\"/>");
    if (hasHeader) {
        ct += QStringLiteral("<Override PartName=\"/word/header1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>");
    }
    if (hasFooter) {
        ct += QStringLiteral("<Override PartName=\"/word/footer1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml\"/>");
    }
    ct += QStringLiteral("</Types>");
    addZipEntry(za, "[Content_Types].xml", ct.toUtf8());

    // _rels/.rels
    const QByteArray rootRels =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
        R"(<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>)"
        R"(</Relationships>)";
    addZipEntry(za, "_rels/.rels", rootRels);

    // word/_rels/document.xml.rels
    QString docRels = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering\" Target=\"numbering.xml\"/>");
    if (hasHeader) {
        docRels += QStringLiteral("<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"header1.xml\"/>");
    }
    if (hasFooter) {
        docRels += QStringLiteral("<Relationship Id=\"rId4\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer\" Target=\"footer1.xml\"/>");
    }
    docRels += QStringLiteral("</Relationships>");
    addZipEntry(za, "word/_rels/document.xml.rels", docRels.toUtf8());

    // word/styles.xml
    const QByteArray stylesXml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:styles xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:pPr><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:b/><w:sz w:val="44"/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:pPr><w:outlineLvl w:val="1"/></w:pPr><w:rPr><w:b/><w:sz w:val="32"/></w:rPr></w:style>)"
        R"(<w:style w:type="paragraph" w:styleId="Heading3"><w:name w:val="heading 3"/><w:pPr><w:outlineLvl w:val="2"/></w:pPr><w:rPr><w:b/><w:sz w:val="26"/></w:rPr></w:style>)"
        R"(</w:styles>)";
    addZipEntry(za, "word/styles.xml", stylesXml);

    // word/numbering.xml (1 = bullet, 2 = decimal)
    const QByteArray numXml =
        R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)"
        R"(<w:numbering xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">)"
        R"(<w:abstractNum w:abstractNumId="0"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="bullet"/><w:lvlText w:val="•"/></w:lvl></w:abstractNum>)"
        R"(<w:abstractNum w:abstractNumId="1"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/></w:lvl></w:abstractNum>)"
        R"(<w:num w:numId="1"><w:abstractNumId w:val="0"/></w:num>)"
        R"(<w:num w:numId="2"><w:abstractNumId w:val="1"/></w:num>)"
        R"(</w:numbering>)";
    addZipEntry(za, "word/numbering.xml", numXml);

    if (hasHeader) {
        pugi::xml_document hDoc;
        appendHeaderFooterXml(hDoc, "w:hdr", meta.headerText);
        addZipEntry(za, "word/header1.xml", xmlToBytes(hDoc));
    }
    if (hasFooter) {
        pugi::xml_document fDoc;
        appendHeaderFooterXml(fDoc, "w:ftr", footerContent);
        addZipEntry(za, "word/footer1.xml", xmlToBytes(fDoc));
    }

    // word/document.xml
    pugi::xml_document wdoc;
    auto decl = wdoc.prepend_child(pugi::node_declaration);
    decl.append_attribute("version") = "1.0";
    decl.append_attribute("encoding") = "UTF-8";
    decl.append_attribute("standalone") = "yes";

    auto root = wdoc.append_child("w:document");
    root.append_attribute("xmlns:w") = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
    root.append_attribute("xmlns:r") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    auto body = root.append_child("w:body");

    QTextFrame *rootFrame = doc->rootFrame();
    for (auto it = rootFrame->begin(); !it.atEnd(); ++it) {
        if (QTextTable *tbl = qobject_cast<QTextTable *>(it.currentFrame())) {
            pugi::xml_node wtbl = body.append_child("w:tbl");
            pugi::xml_node tblPr = wtbl.append_child("w:tblPr");
            pugi::xml_node borders = tblPr.append_child("w:tblBorders");
            for (const char *bname : {"w:top", "w:left", "w:bottom", "w:right", "w:insideH", "w:insideV"}) {
                auto bn = borders.append_child(bname);
                bn.append_attribute("w:val") = "single";
                bn.append_attribute("w:sz") = "6";
                bn.append_attribute("w:color") = "CBD5E1";
            }
            for (int row = 0; row < tbl->rows(); ++row) {
                pugi::xml_node tr = wtbl.append_child("w:tr");
                for (int col = 0; col < tbl->columns(); ++col) {
                    const QTextTableCell cell = tbl->cellAt(row, col);
                    pugi::xml_node tc = tr.append_child("w:tc");
                    pugi::xml_node tcPr = tc.append_child("w:tcPr");
                    const QTextCharFormat cfmt = cell.format();
                    if (cfmt.hasProperty(QTextFormat::BackgroundBrush)) {
                        const QColor bg = cfmt.background().color();
                        if (bg.isValid() && bg.alpha() > 0 && bg != Qt::transparent) {
                            auto shd = tcPr.append_child("w:shd");
                            shd.append_attribute("w:val") = "clear";
                            shd.append_attribute("w:fill") = bg.name().mid(1).toUpper().toUtf8().constData();
                        }
                    }
                    bool anyBlock = false;
                    for (auto cit = cell.begin(); !cit.atEnd(); ++cit) {
                        const QTextBlock cb = cit.currentBlock();
                        if (cb.isValid()) {
                            appendParagraphToDocx(tc, cb);
                            anyBlock = true;
                        }
                    }
                    if (!anyBlock) {
                        tc.append_child("w:p");
                    }
                }
            }
        } else {
            const QTextBlock b = it.currentBlock();
            if (b.isValid()) {
                appendParagraphToDocx(body, b);
            }
        }
    }

    pugi::xml_node sectPr = body.append_child("w:sectPr");
    if (hasHeader) {
        auto hr = sectPr.append_child("w:headerReference");
        hr.append_attribute("w:type") = "default";
        hr.append_attribute("r:id") = "rId3";
    }
    if (hasFooter) {
        auto fr = sectPr.append_child("w:footerReference");
        fr.append_attribute("w:type") = "default";
        fr.append_attribute("r:id") = "rId4";
    }
    auto pgSz = sectPr.append_child("w:pgSz");
    pgSz.append_attribute("w:w") = "11906"; // A4 twips
    pgSz.append_attribute("w:h") = "16838";

    addZipEntry(za, "word/document.xml", xmlToBytes(wdoc));

    if (zip_close(za) != 0) {
        return {false, i18n("Eroare la scrierea fișierului DOCX.", "Error writing DOCX file.")};
    }
    return {true, {}};
}

IoResult loadDocxNative(const QString &path, QTextDocument *doc, DocumentMeta &meta, PaperTheme paperTheme) {
    if (!doc) return {false, i18n("Document invalid.", "Invalid document.")};

    int err = 0;
    zip_t *za = zip_open(path.toLocal8Bit().constData(), ZIP_RDONLY, &err);
    if (!za) {
        return {false, i18n("Nu s-a putut deschide fișierul DOCX.", "Could not open DOCX file.")};
    }

    QByteArray docXml;
    const bool gotDoc = readZipEntry(za, "word/document.xml", docXml);
    QByteArray hdrXml, ftrXml;
    const bool gotHdr = readZipEntry(za, "word/header1.xml", hdrXml);
    const bool gotFtr = readZipEntry(za, "word/footer1.xml", ftrXml);
    zip_close(za);

    if (!gotDoc) {
        return {false, i18n("Arhiva DOCX nu conține word/document.xml.", "DOCX archive is missing word/document.xml.")};
    }

    if (gotHdr) {
        meta.headerText = extractHeaderFooterFromXml(hdrXml);
        meta.showHeader = !meta.headerText.isEmpty();
    }
    if (gotFtr) {
        meta.footerText = extractHeaderFooterFromXml(ftrXml);
        meta.showFooter = !meta.footerText.isEmpty();
        meta.showPageNumbers = meta.footerText.contains(QStringLiteral("{page}"));
    }

    pugi::xml_document xdoc;
    if (!xdoc.load_buffer(docXml.constData(), static_cast<size_t>(docXml.size()))) {
        return {false, i18n("Fișierul word/document.xml este invalid.", "Invalid word/document.xml.")};
    }

    doc->clear();
    QTextCursor cursor(doc);
    QTextList *activeList = nullptr;
    int activeNumId = 0;
    bool firstBlock = true;

    const auto body = xdoc.child("w:document").child("w:body");
    for (pugi::xml_node node : body.children()) {
        const QString name = QString::fromLatin1(node.name());
        if (name == QStringLiteral("w:p")) {
            readDocxParagraphIntoCursor(node, cursor, paperTheme, activeList, activeNumId, firstBlock);
        } else if (name == QStringLiteral("w:tbl")) {
            activeList = nullptr;
            activeNumId = 0;
            std::vector<std::vector<pugi::xml_node>> rowsData;
            int maxCols = 0;
            for (pugi::xml_node tr : node.children("w:tr")) {
                std::vector<pugi::xml_node> rowCells;
                for (pugi::xml_node tc : tr.children("w:tc")) {
                    rowCells.push_back(tc);
                }
                maxCols = std::max(maxCols, static_cast<int>(rowCells.size()));
                rowsData.push_back(std::move(rowCells));
            }
            if (!rowsData.empty() && maxCols > 0) {
                QTextTableFormat tf;
                tf.setCellPadding(6);
                tf.setCellSpacing(0);
                tf.setBorder(0.8);
                tf.setBorderBrush(paperBorderColor(paperTheme));
                tf.setWidth(QTextLength(QTextLength::PercentageLength, 100));
                QTextTable *tbl = cursor.insertTable(static_cast<int>(rowsData.size()), maxCols, tf);
                for (int r = 0; r < static_cast<int>(rowsData.size()); ++r) {
                    for (int c = 0; c < static_cast<int>(rowsData[r].size()); ++c) {
                        const auto tc = rowsData[r][c];
                        QTextTableCell cell = tbl->cellAt(r, c);
                        if (const auto shd = tc.child("w:tcPr").child("w:shd")) {
                            const QString fill = QString::fromUtf8(shd.attribute("w:fill").value());
                            if (fill.size() == 6 && fill != QStringLiteral("auto")) {
                                QTextCharFormat cfmt = cell.format();
                                cfmt.setBackground(QColor(QLatin1Char('#') + fill));
                                cell.setFormat(cfmt);
                            }
                        }
                        QTextCursor cellCur = cell.firstCursorPosition();
                        QTextList *cellList = nullptr;
                        int cellNumId = 0;
                        bool cellFirst = true;
                        for (pugi::xml_node p : tc.children("w:p")) {
                            readDocxParagraphIntoCursor(p, cellCur, paperTheme, cellList, cellNumId, cellFirst);
                        }
                    }
                }
                cursor.movePosition(QTextCursor::End);
                firstBlock = false;
            }
        }
    }

    return {true, {}};
}

IoResult loadDocumentFromFile(const QString &path, QTextDocument *doc, DocumentMeta &meta, PaperTheme paperTheme) {
    if (!doc) return {false, i18n("Document invalid.", "Invalid document.")};
    const DocFormat fmt = detectFormatFromPath(path);
    meta = DocumentMeta{};
    meta.title = QFileInfo(path).completeBaseName();

    if (fmt == DocFormat::Docx) {
        return loadDocxNative(path, doc, meta, paperTheme);
    }

    if (fmt == DocFormat::Odt) {
        const QString lo = QStandardPaths::findExecutable(QStringLiteral("libreoffice"));
        if (!lo.isEmpty()) {
            QTemporaryDir tmp;
            if (tmp.isValid()) {
                QProcess proc;
                proc.start(lo, {QStringLiteral("--headless"), QStringLiteral("--convert-to"), QStringLiteral("docx"),
                                QStringLiteral("--outdir"), tmp.path(), path});
                if (proc.waitForFinished(12000) && proc.exitCode() == 0) {
                    const QString converted = tmp.path() + QLatin1Char('/') + QFileInfo(path).completeBaseName() + QStringLiteral(".docx");
                    if (QFileInfo::exists(converted)) {
                        return loadDocxNative(converted, doc, meta, paperTheme);
                    }
                }
            }
        }
        return readFallbackOdt(path, doc, meta, paperTheme);
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {false, i18n("Nu s-a putut citi fișierul: ", "Could not read file: ") + f.errorString()};
    }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();

    if (fmt == DocFormat::Html) {
        parseRichHtmlMeta(text, meta);
        doc->setHtml(text);
        return {true, {}};
    }
    if (fmt == DocFormat::Markdown) {
        doc->setMarkdown(text, QTextDocument::MarkdownDialectGitHub);
        return {true, {}};
    }
    doc->setPlainText(text);
    return {true, {}};
}

IoResult saveDocumentToFile(const QString &path, const QTextDocument *doc, const DocumentMeta &meta) {
    if (!doc) return {false, i18n("Document invalid.", "Invalid document.")};
    const DocFormat fmt = detectFormatFromPath(path);

    if (fmt == DocFormat::Pdf) {
        return exportDocumentToPdf(path, doc, meta);
    }
    if (fmt == DocFormat::Docx) {
        return saveDocxNative(path, doc, meta);
    }
    if (fmt == DocFormat::Odt) {
        const QString lo = QStandardPaths::findExecutable(QStringLiteral("libreoffice"));
        if (!lo.isEmpty()) {
            QTemporaryDir tmp;
            if (tmp.isValid()) {
                const QString tempDocx = tmp.path() + QStringLiteral("/export_source.docx");
                if (saveDocxNative(tempDocx, doc, meta).ok) {
                    QProcess proc;
                    proc.start(lo, {QStringLiteral("--headless"), QStringLiteral("--convert-to"), QStringLiteral("odt"),
                                    QStringLiteral("--outdir"), tmp.path(), tempDocx});
                    if (proc.waitForFinished(12000) && proc.exitCode() == 0) {
                        const QString outOdt = tmp.path() + QStringLiteral("/export_source.odt");
                        if (QFileInfo::exists(outOdt)) {
                            QFile::remove(path);
                            if (QFile::copy(outOdt, path)) {
                                return {true, {}};
                            }
                        }
                    }
                }
            }
        }
        return writeFallbackOdt(path, doc, meta);
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {false, i18n("Nu s-a putut salva fișierul: ", "Could not save file: ") + f.errorString()};
    }
    QByteArray out;
    if (fmt == DocFormat::Html) {
        out = serializeDocumentToRichHtml(doc, meta).toUtf8();
    } else if (fmt == DocFormat::Markdown) {
        out = doc->toMarkdown(QTextDocument::MarkdownDialectGitHub).toUtf8();
    } else {
        out = doc->toPlainText().toUtf8();
    }
    f.write(out);
    f.close();
    return {true, {}};
}

IoResult exportDocumentToPdf(const QString &path, const QTextDocument *doc, const DocumentMeta &meta) {
    if (!doc) return {false, i18n("Document invalid.", "Invalid document.")};

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(meta.marginMmLeft, meta.marginMmTop, meta.marginMmRight, meta.marginMmBottom), QPageLayout::Millimeter);

    // Clone into a print-ready light-paper document so dark studio UI never prints dark ink on dark paper
    std::unique_ptr<QTextDocument> printDoc(doc->clone());
    rethemeDocumentColors(printDoc.get(), PaperTheme::DarkStudio, PaperTheme::Light);

    const QRectF pageRectPx = printer.pageRect(QPrinter::DevicePixel);
    const qreal dpi = printer.resolution();
    const qreal hfReserve = (dpi / 25.4) * 10.0; // 10mm for header/footer band

    const bool drawHeader = meta.showHeader || !meta.headerText.trimmed().isEmpty();
    const bool drawFooter = meta.showFooter || !meta.footerText.trimmed().isEmpty() || meta.showPageNumbers;

    const qreal topPad = drawHeader ? hfReserve : 0.0;
    const qreal botPad = drawFooter ? hfReserve : 0.0;
    const qreal contentW = pageRectPx.width();
    const qreal contentH = std::max(100.0, pageRectPx.height() - topPad - botPad);

    printDoc->setPageSize(QSizeF(contentW, contentH));
    const int totalPages = std::max(1, printDoc->pageCount());

    QPainter painter;
    if (!painter.begin(&printer)) {
        return {false, i18n("Nu s-a putut inițializa exportul PDF.", "Could not initialize PDF export.")};
    }

    QFont hfFont(QStringLiteral("Inter"), 9);
    QPen rulePen(QColor(QStringLiteral("#CBD5E1")), std::max(1.0, dpi / 150.0));
    const QColor hfColor(QStringLiteral("#475569"));

    for (int page = 0; page < totalPages; ++page) {
        if (page > 0) {
            printer.newPage();
        }

        // Draw body content clipped to exact page slice
        painter.save();
        painter.translate(0, topPad - page * contentH);
        const QRectF clipRect(0, page * contentH, contentW, contentH);
        QAbstractTextDocumentLayout::PaintContext ctx;
        ctx.clip = clipRect;
        printDoc->documentLayout()->draw(&painter, ctx);
        painter.restore();

        painter.setFont(hfFont);
        painter.setPen(hfColor);

        if (drawHeader && !meta.headerText.trimmed().isEmpty()) {
            const QString hText = expandHeaderFooter(meta.headerText, page + 1, totalPages, meta.title);
            const QRectF hRect(0, 0, contentW, topPad - (dpi / 25.4) * 2.5);
            painter.drawText(hRect, Qt::AlignLeft | Qt::AlignVCenter, hText);
            painter.setPen(rulePen);
            painter.drawLine(QPointF(0, topPad - (dpi / 25.4) * 2.0), QPointF(contentW, topPad - (dpi / 25.4) * 2.0));
        }

        if (drawFooter) {
            painter.setPen(rulePen);
            const qreal ruleY = pageRectPx.height() - botPad + (dpi / 25.4) * 2.0;
            painter.drawLine(QPointF(0, ruleY), QPointF(contentW, ruleY));

            painter.setPen(hfColor);
            const QRectF fRect(0, ruleY + (dpi / 25.4) * 0.5, contentW, botPad - (dpi / 25.4) * 2.5);
            QString fLeft = expandHeaderFooter(meta.footerText, page + 1, totalPages, meta.title);
            const QString pageStr = formatPageNumberLabel(page + 1, totalPages);

            if (!fLeft.isEmpty() && !fLeft.contains(QString::number(page + 1)) && meta.showPageNumbers) {
                painter.drawText(fRect, Qt::AlignLeft | Qt::AlignVCenter, fLeft);
                painter.drawText(fRect, Qt::AlignRight | Qt::AlignVCenter, pageStr);
            } else if (!fLeft.isEmpty()) {
                painter.drawText(fRect, Qt::AlignCenter | Qt::AlignVCenter, fLeft);
            } else if (meta.showPageNumbers) {
                painter.drawText(fRect, Qt::AlignRight | Qt::AlignVCenter, pageStr);
            }
        }
    }

    painter.end();
    if (!QFileInfo::exists(path) || QFileInfo(path).size() < 256) {
        return {false, i18n("Exportul PDF a eșuat sau fișierul rezultat este gol.", "PDF export failed or output file is empty.")};
    }
    return {true, {}};
}

} // namespace omaword
