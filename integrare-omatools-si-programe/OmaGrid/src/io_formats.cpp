#include "io_formats.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QMap>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPrinter>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <pugixml.hpp>
#include <zip.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

namespace omagrid::io {

namespace {

QString colorToArgbHex(const QColor &c) {
    if (!c.isValid())
        return QStringLiteral("FF000000");
    return QStringLiteral("FF%1%2%3")
        .arg(c.red(), 2, 16, QLatin1Char('0'))
        .arg(c.green(), 2, 16, QLatin1Char('0'))
        .arg(c.blue(), 2, 16, QLatin1Char('0'))
        .toUpper();
}

QColor argbHexToColor(const QString &hex) {
    QString h = hex.trimmed();
    if (h.startsWith(QLatin1Char('#')))
        h = h.mid(1);
    if (h.size() == 8)
        h = h.mid(2); // strip AA
    if (h.size() != 6)
        return {};
    return QColor(QLatin1Char('#') + h);
}

QString serializeXml(const pugi::xml_document &doc) {
    std::ostringstream oss;
    doc.save(oss, "", pugi::format_raw, pugi::encoding_utf8);
    return QString::fromStdString(oss.str());
}

bool addZipEntry(zip_t *za, const char *name, const QByteArray &data, QString &errOut) {
    zip_source_t *src = zip_source_buffer(za, data.constData(), static_cast<zip_uint64_t>(data.size()), 0);
    if (!src) {
        errOut = QStringLiteral("zip_source_buffer failed for %1").arg(QString::fromUtf8(name));
        return false;
    }
    // Note: zip_file_add takes ownership of src ONLY on success; to keep data alive until zip_close, copy!
    void *copyBuf = std::malloc(std::max<size_t>(1, data.size()));
    if (!copyBuf) {
        zip_source_free(src);
        errOut = QStringLiteral("Out of memory writing zip entry");
        return false;
    }
    zip_source_free(src);
    if (!data.isEmpty())
        std::memcpy(copyBuf, data.constData(), static_cast<size_t>(data.size()));
    zip_source_t *owned = zip_source_buffer(za, copyBuf, static_cast<zip_uint64_t>(data.size()), 1);
    if (!owned) {
        std::free(copyBuf);
        errOut = QStringLiteral("zip_source_buffer failed for %1").arg(QString::fromUtf8(name));
        return false;
    }
    if (zip_file_add(za, name, owned, ZIP_FL_OVERWRITE | ZIP_FL_ENC_UTF_8) < 0) {
        zip_source_free(owned);
        errOut = QStringLiteral("zip_file_add failed for %1: %2")
                     .arg(QString::fromUtf8(name), QString::fromUtf8(zip_strerror(za)));
        return false;
    }
    return true;
}

bool readZipEntry(zip_t *za, const std::string &name, QByteArray &out) {
    zip_stat_t st;
    zip_stat_init(&st);
    if (zip_stat(za, name.c_str(), 0, &st) != 0)
        return false;
    zip_file_t *zf = zip_fopen(za, name.c_str(), 0);
    if (!zf)
        return false;
    out.resize(static_cast<qsizetype>(st.size));
    zip_uint64_t total = 0;
    while (total < st.size) {
        const zip_int64_t n = zip_fread(zf, out.data() + total, st.size - total);
        if (n <= 0) {
            zip_fclose(zf);
            return false;
        }
        total += static_cast<zip_uint64_t>(n);
    }
    zip_fclose(zf);
    return true;
}

QString escapeCsvField(const QString &s, QChar delim) {
    bool needsQuote = s.contains(delim) || s.contains(QLatin1Char('"')) ||
                      s.contains(QLatin1Char('\n')) || s.contains(QLatin1Char('\r'));
    if (!needsQuote)
        return s;
    QString out = s;
    out.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + out + QLatin1Char('"');
}

QChar detectDelimiter(const QString &sample) {
    int commas = 0, semis = 0, tabs = 0;
    bool inQuote = false;
    int lineCount = 0;
    for (int i = 0; i < sample.size() && lineCount < 10; ++i) {
        const QChar c = sample[i];
        if (c == QLatin1Char('"')) {
            inQuote = !inQuote;
        } else if (!inQuote) {
            if (c == QLatin1Char(',')) ++commas;
            else if (c == QLatin1Char(';')) ++semis;
            else if (c == QLatin1Char('\t')) ++tabs;
            else if (c == QLatin1Char('\n')) ++lineCount;
        }
    }
    if (tabs >= commas && tabs >= semis && tabs > 0)
        return QLatin1Char('\t');
    if (semis > commas)
        return QLatin1Char(';');
    return QLatin1Char(',');
}

QVector<QStringList> parseCsvRfc4180(const QString &text, QChar delim) {
    QVector<QStringList> rows;
    QStringList curRow;
    QString field;
    bool inQuotes = false;
    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = text[i];
        if (inQuotes) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < n && text[i + 1] == QLatin1Char('"')) {
                    field += QLatin1Char('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field += c;
            }
        } else {
            if (c == QLatin1Char('"') && field.isEmpty()) {
                inQuotes = true;
            } else if (c == delim) {
                curRow.push_back(field);
                field.clear();
            } else if (c == QLatin1Char('\r')) {
                if (i + 1 < n && text[i + 1] == QLatin1Char('\n'))
                    ++i;
                curRow.push_back(field);
                field.clear();
                rows.push_back(curRow);
                curRow.clear();
            } else if (c == QLatin1Char('\n')) {
                curRow.push_back(field);
                field.clear();
                rows.push_back(curRow);
                curRow.clear();
            } else {
                field += c;
            }
        }
    }
    if (!field.isEmpty() || !curRow.isEmpty()) {
        curRow.push_back(field);
        rows.push_back(curRow);
    }
    return rows;
}

int numFmtIdFor(NumberFormat fmt, int decimals) {
    Q_UNUSED(decimals);
    switch (fmt) {
    case NumberFormat::General:     return 0;
    case NumberFormat::Number:      return 164;
    case NumberFormat::CurrencyRON: return 165;
    case NumberFormat::CurrencyEUR: return 166;
    case NumberFormat::CurrencyGBP: return 167;
    case NumberFormat::Percent:     return 168;
    case NumberFormat::Date:        return 169;
    }
    return 0;
}

NumberFormat detectNumFmtFromCode(const QString &code, int numFmtId, int &decimalsOut) {
    const QString u = code.toUpper();
    if (u.contains(QStringLiteral("RON"))) {
        decimalsOut = u.contains(QStringLiteral(".00")) ? 2 : 0;
        return NumberFormat::CurrencyRON;
    }
    if (u.contains(QStringLiteral("€")) || u.contains(QStringLiteral("EUR"))) {
        decimalsOut = u.contains(QStringLiteral(".00")) ? 2 : 0;
        return NumberFormat::CurrencyEUR;
    }
    if (u.contains(QStringLiteral("£")) || u.contains(QStringLiteral("GBP"))) {
        decimalsOut = u.contains(QStringLiteral(".00")) ? 2 : 0;
        return NumberFormat::CurrencyGBP;
    }
    if (numFmtId == 9 || numFmtId == 10 || u.contains(QLatin1Char('%'))) {
        decimalsOut = u.contains(QStringLiteral(".00")) ? 2 : (u.contains(QStringLiteral(".0")) ? 1 : 0);
        return NumberFormat::Percent;
    }
    if ((numFmtId >= 14 && numFmtId <= 22) ||
        (u.contains(QStringLiteral("YY")) && (u.contains(QStringLiteral("MM")) || u.contains(QStringLiteral("DD"))))) {
        return NumberFormat::Date;
    }
    if (numFmtId == 1 || numFmtId == 2 || numFmtId == 3 || numFmtId == 4 || u.contains(QStringLiteral("0.0"))) {
        decimalsOut = u.contains(QStringLiteral(".00")) ? 2 : (u.contains(QStringLiteral(".0")) ? 1 : 0);
        return NumberFormat::Number;
    }
    return NumberFormat::General;
}

} // namespace

bool loadWorkbook(const QString &path, Workbook &wb, QString &errOut) {
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("csv") || ext == QStringLiteral("tsv"))
        return loadCsv(path, wb, errOut);
    if (ext == QStringLiteral("xlsx"))
        return loadXlsx(path, wb, errOut);
    if (ext == QStringLiteral("ods"))
        return loadOds(path, wb, errOut);
    errOut = QStringLiteral("Unsupported format: .%1").arg(ext);
    return false;
}

bool saveWorkbook(const QString &path, const Workbook &wb, QString &errOut) {
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == QStringLiteral("csv"))
        return saveCsv(path, wb, wb.activeSheetIndex(), errOut, QLatin1Char(','));
    if (ext == QStringLiteral("tsv"))
        return saveCsv(path, wb, wb.activeSheetIndex(), errOut, QLatin1Char('\t'));
    if (ext == QStringLiteral("xlsx"))
        return saveXlsx(path, wb, errOut);
    if (ext == QStringLiteral("ods"))
        return saveOds(path, wb, errOut);
    if (ext == QStringLiteral("pdf"))
        return exportPdf(path, wb, wb.activeSheetIndex(), errOut);
    errOut = QStringLiteral("Unsupported format: .%1").arg(ext);
    return false;
}

bool loadCsv(const QString &path, Workbook &wb, QString &errOut) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        errOut = f.errorString();
        return false;
    }
    QByteArray raw = f.readAll();
    if (raw.startsWith("\xEF\xBB\xBF"))
        raw = raw.mid(3);
    const QString text = QString::fromUtf8(raw);
    const QChar delim = (QFileInfo(path).suffix().toLower() == QStringLiteral("tsv"))
                            ? QLatin1Char('\t')
                            : detectDelimiter(text);
    const auto rows = parseCsvRfc4180(text, delim);

    wb.resetNew(QFileInfo(path).completeBaseName());
    Sheet &sh = wb.sheet(0);
    for (int r = 0; r < rows.size(); ++r) {
        const QStringList &row = rows[r];
        for (int c = 0; c < row.size(); ++c) {
            if (!row[c].isEmpty()) {
                CellData &cd = sh.cellRef(r, c);
                cd.rawInput = row[c];
                if (!cd.isFormula()) {
                    bool isDate = false;
                    cd.computed = parseRawLiteral(row[c], isDate);
                    if (isDate) {
                        cd.style.numFmt = NumberFormat::Date;
                        cd.hasStyle = true;
                    }
                }
            }
        }
    }
    wb.recalculateAll();
    wb.setFilePath(path);
    wb.setDirty(false);
    wb.clearHistory();
    return true;
}

bool saveCsv(const QString &path, const Workbook &wb, int sheetIdx, QString &errOut, QChar delimiter) {
    if (sheetIdx < 0 || sheetIdx >= wb.sheetCount()) {
        errOut = QStringLiteral("Invalid sheet index");
        return false;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        errOut = f.errorString();
        return false;
    }
    const Sheet &sh = wb.sheet(sheetIdx);
    const int maxR = sh.maxUsedRow();
    const int maxC = sh.maxUsedCol();
    QByteArray out;
    out.append("\xEF\xBB\xBF"); // UTF-8 BOM for Excel friendliness
    for (int r = 0; r <= maxR; ++r) {
        QStringList fields;
        for (int c = 0; c <= maxC; ++c) {
            const CellData *cd = sh.findCell(r, c);
            if (!cd || cd->rawInput.isEmpty()) {
                fields.push_back(QString());
            } else if (cd->isFormula()) {
                fields.push_back(escapeCsvField(formatCellValue(cd->computed, CellStyle{}), delimiter));
            } else {
                fields.push_back(escapeCsvField(cd->rawInput, delimiter));
            }
        }
        out += (fields.join(delimiter) + QLatin1Char('\n')).toUtf8();
    }
    f.write(out);
    f.close();
    return true;
}

bool saveXlsx(const QString &path, const Workbook &wb, QString &errOut) {
    // Remove existing file so zip_open creates a clean archive
    QFile::remove(path);

    int zipErr = 0;
    zip_t *za = zip_open(path.toUtf8().constData(), ZIP_CREATE | ZIP_TRUNCATE, &zipErr);
    if (!za) {
        errOut = QStringLiteral("Cannot create XLSX archive (zip error %1)").arg(zipErr);
        return false;
    }

    // Build shared strings table
    QHash<QString, int> ssMap;
    QStringList sharedStrings;
    auto internStr = [&](const QString &s) -> int {
        auto it = ssMap.constFind(s);
        if (it != ssMap.cend())
            return *it;
        const int idx = sharedStrings.size();
        ssMap.insert(s, idx);
        sharedStrings.push_back(s);
        return idx;
    };

    // Build deduplicated style tables
    struct FontKey {
        QString name;
        int size = 11;
        bool bold = false;
        bool italic = false;
        bool underline = false;
        QString colorArgb;
        bool operator==(const FontKey &o) const = default;
    };
    struct XfKey {
        int numFmtId = 0;
        int fontId = 0;
        int fillId = 0;
        int borderId = 0;
        HAlign align = HAlign::Auto;
        bool operator==(const XfKey &o) const = default;
    };

    QVector<FontKey> fonts;
    fonts.push_back({QStringLiteral("Calibri"), 11, false, false, false, QStringLiteral("FF000000")});
    QVector<QString> fills; // index 0 = none, 1 = gray125
    fills.push_back(QStringLiteral("__NONE__"));
    fills.push_back(QStringLiteral("__GRAY125__"));
    // borderId 0 = none, 1 = thin
    QVector<XfKey> xfs;
    xfs.push_back({0, 0, 0, 0, HAlign::Auto});

    auto getStyleId = [&](const CellStyle &st) -> int {
        FontKey fk;
        fk.name = st.fontFamily.isEmpty() ? QStringLiteral("Calibri") : st.fontFamily;
        fk.size = std::max(6, st.fontSize);
        fk.bold = st.bold;
        fk.italic = st.italic;
        fk.underline = st.underline;
        fk.colorArgb = st.textColor.isValid() ? colorToArgbHex(st.textColor) : QStringLiteral("FF000000");
        int fontId = fonts.indexOf(fk);
        if (fontId < 0) {
            fontId = fonts.size();
            fonts.push_back(fk);
        }

        int fillId = 0;
        if (st.bgColor.isValid()) {
            const QString bgHex = colorToArgbHex(st.bgColor);
            fillId = fills.indexOf(bgHex);
            if (fillId < 0) {
                fillId = fills.size();
                fills.push_back(bgHex);
            }
        }

        const int borderId = st.border ? 1 : 0;
        const int numFmtId = numFmtIdFor(st.numFmt, st.decimals);
        XfKey xk{numFmtId, fontId, fillId, borderId, st.hAlign};
        int xfId = xfs.indexOf(xk);
        if (xfId < 0) {
            xfId = xfs.size();
            xfs.push_back(xk);
        }
        return xfId;
    };

    // Generate each worksheet XML first so sharedStrings & styles are fully populated
    QVector<QByteArray> sheetXmls;
    sheetXmls.reserve(wb.sheetCount());

    for (int s = 0; s < wb.sheetCount(); ++s) {
        const Sheet &sh = wb.sheet(s);
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";

        auto ws = doc.append_child("worksheet");
        ws.append_attribute("xmlns") = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

        // Column widths
        if (!sh.colWidths.isEmpty()) {
            auto colsNode = ws.append_child("cols");
            QList<int> colKeys = sh.colWidths.keys();
            std::sort(colKeys.begin(), colKeys.end());
            for (int c : colKeys) {
                auto colNode = colsNode.append_child("col");
                colNode.append_attribute("min") = c + 1;
                colNode.append_attribute("max") = c + 1;
                const double charWidth = std::max(6.0, sh.colWidths[c] / 7.2);
                colNode.append_attribute("width") = QString::number(charWidth, 'f', 2).toUtf8().constData();
                colNode.append_attribute("customWidth") = "1";
            }
        }

        auto sheetData = ws.append_child("sheetData");
        QMap<int, QVector<int>> rowToCols;
        for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
            if (it.value().isEmpty())
                continue;
            rowToCols[keyRow(it.key())].push_back(keyCol(it.key()));
        }
        for (auto rit = rowToCols.begin(); rit != rowToCols.end(); ++rit) {
            const int r = rit.key();
            auto &cols = rit.value();
            std::sort(cols.begin(), cols.end());
            auto rowNode = sheetData.append_child("row");
            rowNode.append_attribute("r") = r + 1;
            if (sh.rowHeights.contains(r)) {
                rowNode.append_attribute("ht") = QString::number(sh.rowHeights[r] * 0.75, 'f', 1).toUtf8().constData();
                rowNode.append_attribute("customHeight") = "1";
            }
            for (int c : cols) {
                const CellData *cd = sh.findCell(r, c);
                if (!cd || cd->isEmpty())
                    continue;
                auto cNode = rowNode.append_child("c");
                const QString ref = formatAddress(r, c);
                cNode.append_attribute("r") = ref.toUtf8().constData();
                const int sid = cd->hasStyle ? getStyleId(cd->style) : 0;
                if (sid > 0)
                    cNode.append_attribute("s") = sid;

                if (cd->isFormula()) {
                    auto fNode = cNode.append_child("f");
                    fNode.text().set(cd->rawInput.mid(1).toUtf8().constData());
                    if (const auto *d = std::get_if<double>(&cd->computed)) {
                        cNode.append_child("v").text().set(QString::number(*d, 'g', 15).toUtf8().constData());
                    } else if (const auto *b = std::get_if<bool>(&cd->computed)) {
                        cNode.append_attribute("t") = "b";
                        cNode.append_child("v").text().set(*b ? "1" : "0");
                    } else if (const auto *str = std::get_if<QString>(&cd->computed)) {
                        cNode.append_attribute("t") = "str";
                        cNode.append_child("v").text().set(str->toUtf8().constData());
                    } else if (const auto *err = std::get_if<CellError>(&cd->computed)) {
                        cNode.append_attribute("t") = "e";
                        cNode.append_child("v").text().set(errorToString(*err).toUtf8().constData());
                    }
                } else if (const auto *d = std::get_if<double>(&cd->computed)) {
                    cNode.append_child("v").text().set(QString::number(*d, 'g', 15).toUtf8().constData());
                } else if (const auto *b = std::get_if<bool>(&cd->computed)) {
                    cNode.append_attribute("t") = "b";
                    cNode.append_child("v").text().set(*b ? "1" : "0");
                } else if (!cd->rawInput.isEmpty()) {
                    const int sIdx = internStr(cd->rawInput);
                    cNode.append_attribute("t") = "s";
                    cNode.append_child("v").text().set(sIdx);
                }
            }
        }
        sheetXmls.push_back(serializeXml(doc).toUtf8());
    }

    // [Content_Types].xml
    QByteArray contentTypesXml;
    {
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";
        auto types = doc.append_child("Types");
        types.append_attribute("xmlns") = "http://schemas.openxmlformats.org/package/2006/content-types";
        auto d1 = types.append_child("Default");
        d1.append_attribute("Extension") = "rels";
        d1.append_attribute("ContentType") = "application/vnd.openxmlformats-package.relationships+xml";
        auto d2 = types.append_child("Default");
        d2.append_attribute("Extension") = "xml";
        d2.append_attribute("ContentType") = "application/xml";
        auto o1 = types.append_child("Override");
        o1.append_attribute("PartName") = "/xl/workbook.xml";
        o1.append_attribute("ContentType") = "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml";
        auto o2 = types.append_child("Override");
        o2.append_attribute("PartName") = "/xl/styles.xml";
        o2.append_attribute("ContentType") = "application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml";
        auto o3 = types.append_child("Override");
        o3.append_attribute("PartName") = "/xl/sharedStrings.xml";
        o3.append_attribute("ContentType") = "application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml";
        for (int s = 0; s < wb.sheetCount(); ++s) {
            auto os = types.append_child("Override");
            os.append_attribute("PartName") = QStringLiteral("/xl/worksheets/sheet%1.xml").arg(s + 1).toUtf8().constData();
            os.append_attribute("ContentType") = "application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml";
        }
        contentTypesXml = serializeXml(doc).toUtf8();
    }

    // _rels/.rels
    const QByteArray rootRelsXml = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "</Relationships>");

    // xl/workbook.xml
    QByteArray workbookXml;
    {
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";
        auto wbn = doc.append_child("workbook");
        wbn.append_attribute("xmlns") = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
        wbn.append_attribute("xmlns:r") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
        auto sheetsNode = wbn.append_child("sheets");
        for (int s = 0; s < wb.sheetCount(); ++s) {
            auto sn = sheetsNode.append_child("sheet");
            sn.append_attribute("name") = wb.sheet(s).name.toUtf8().constData();
            sn.append_attribute("sheetId") = s + 1;
            sn.append_attribute("r:id") = QStringLiteral("rId%1").arg(s + 1).toUtf8().constData();
        }
        workbookXml = serializeXml(doc).toUtf8();
    }

    // xl/_rels/workbook.xml.rels
    QByteArray wbRelsXml;
    {
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";
        auto rels = doc.append_child("Relationships");
        rels.append_attribute("xmlns") = "http://schemas.openxmlformats.org/package/2006/relationships";
        for (int s = 0; s < wb.sheetCount(); ++s) {
            auto r = rels.append_child("Relationship");
            r.append_attribute("Id") = QStringLiteral("rId%1").arg(s + 1).toUtf8().constData();
            r.append_attribute("Type") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet";
            r.append_attribute("Target") = QStringLiteral("worksheets/sheet%1.xml").arg(s + 1).toUtf8().constData();
        }
        auto rs = rels.append_child("Relationship");
        rs.append_attribute("Id") = QStringLiteral("rId%1").arg(wb.sheetCount() + 1).toUtf8().constData();
        rs.append_attribute("Type") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles";
        rs.append_attribute("Target") = "styles.xml";
        auto rss = rels.append_child("Relationship");
        rss.append_attribute("Id") = QStringLiteral("rId%1").arg(wb.sheetCount() + 2).toUtf8().constData();
        rss.append_attribute("Type") = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/sharedStrings";
        rss.append_attribute("Target") = "sharedStrings.xml";
        wbRelsXml = serializeXml(doc).toUtf8();
    }

    // xl/sharedStrings.xml
    QByteArray ssXml;
    {
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";
        auto sst = doc.append_child("sst");
        sst.append_attribute("xmlns") = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
        sst.append_attribute("count") = sharedStrings.size();
        sst.append_attribute("uniqueCount") = sharedStrings.size();
        for (const QString &str : sharedStrings) {
            auto t = sst.append_child("si").append_child("t");
            t.append_attribute("xml:space") = "preserve";
            t.text().set(str.toUtf8().constData());
        }
        ssXml = serializeXml(doc).toUtf8();
    }

    // xl/styles.xml
    QByteArray stylesXml;
    {
        pugi::xml_document doc;
        auto decl = doc.prepend_child(pugi::node_declaration);
        decl.append_attribute("version") = "1.0";
        decl.append_attribute("encoding") = "UTF-8";
        decl.append_attribute("standalone") = "yes";
        auto ss = doc.append_child("styleSheet");
        ss.append_attribute("xmlns") = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

        auto numFmts = ss.append_child("numFmts");
        numFmts.append_attribute("count") = 6;
        auto addNf = [&](int id, const char *code) {
            auto nf = numFmts.append_child("numFmt");
            nf.append_attribute("numFmtId") = id;
            nf.append_attribute("formatCode") = code;
        };
        addNf(164, "#,##0.00");
        addNf(165, "#,##0.00 \"RON\"");
        addNf(166, "#,##0.00 \"€\"");
        addNf(167, "\"£\"#,##0.00");
        addNf(168, "0.0%");
        addNf(169, "yyyy-mm-dd");

        auto fontsNode = ss.append_child("fonts");
        fontsNode.append_attribute("count") = fonts.size();
        for (const FontKey &fk : fonts) {
            auto fn = fontsNode.append_child("font");
            if (fk.bold) fn.append_child("b");
            if (fk.italic) fn.append_child("i");
            if (fk.underline) fn.append_child("u");
            fn.append_child("sz").append_attribute("val") = fk.size;
            fn.append_child("color").append_attribute("rgb") = fk.colorArgb.toUtf8().constData();
            fn.append_child("name").append_attribute("val") = fk.name.toUtf8().constData();
        }

        auto fillsNode = ss.append_child("fills");
        fillsNode.append_attribute("count") = fills.size();
        for (int i = 0; i < fills.size(); ++i) {
            auto pf = fillsNode.append_child("fill").append_child("patternFill");
            if (i == 0) {
                pf.append_attribute("patternType") = "none";
            } else if (i == 1) {
                pf.append_attribute("patternType") = "gray125";
            } else {
                pf.append_attribute("patternType") = "solid";
                pf.append_child("fgColor").append_attribute("rgb") = fills[i].toUtf8().constData();
                pf.append_child("bgColor").append_attribute("indexed") = "64";
            }
        }

        auto bordersNode = ss.append_child("borders");
        bordersNode.append_attribute("count") = 2;
        auto b0 = bordersNode.append_child("border");
        b0.append_child("left"); b0.append_child("right"); b0.append_child("top"); b0.append_child("bottom"); b0.append_child("diagonal");
        auto b1 = bordersNode.append_child("border");
        auto addSide = [](pugi::xml_node &b, const char *side) {
            auto s = b.append_child(side);
            s.append_attribute("style") = "thin";
            s.append_child("color").append_attribute("rgb") = "FF3B4A62";
        };
        addSide(b1, "left"); addSide(b1, "right"); addSide(b1, "top"); addSide(b1, "bottom");
        b1.append_child("diagonal");

        auto cellStyleXfs = ss.append_child("cellStyleXfs");
        cellStyleXfs.append_attribute("count") = 1;
        auto csx = cellStyleXfs.append_child("xf");
        csx.append_attribute("numFmtId") = 0; csx.append_attribute("fontId") = 0;
        csx.append_attribute("fillId") = 0; csx.append_attribute("borderId") = 0;

        auto cellXfs = ss.append_child("cellXfs");
        cellXfs.append_attribute("count") = xfs.size();
        for (const XfKey &xk : xfs) {
            auto xf = cellXfs.append_child("xf");
            xf.append_attribute("numFmtId") = xk.numFmtId;
            xf.append_attribute("fontId") = xk.fontId;
            xf.append_attribute("fillId") = xk.fillId;
            xf.append_attribute("borderId") = xk.borderId;
            xf.append_attribute("xfId") = 0;
            if (xk.numFmtId > 0) xf.append_attribute("applyNumberFormat") = "1";
            if (xk.fontId > 0) xf.append_attribute("applyFont") = "1";
            if (xk.fillId > 0) xf.append_attribute("applyFill") = "1";
            if (xk.borderId > 0) xf.append_attribute("applyBorder") = "1";
            if (xk.align != HAlign::Auto) {
                xf.append_attribute("applyAlignment") = "1";
                auto al = xf.append_child("alignment");
                al.append_attribute("vertical") = "center";
                al.append_attribute("horizontal") =
                    (xk.align == HAlign::Left) ? "left" :
                    (xk.align == HAlign::Center) ? "center" : "right";
            }
        }

        stylesXml = serializeXml(doc).toUtf8();
    }

    bool ok = addZipEntry(za, "[Content_Types].xml", contentTypesXml, errOut) &&
              addZipEntry(za, "_rels/.rels", rootRelsXml, errOut) &&
              addZipEntry(za, "xl/workbook.xml", workbookXml, errOut) &&
              addZipEntry(za, "xl/_rels/workbook.xml.rels", wbRelsXml, errOut) &&
              addZipEntry(za, "xl/sharedStrings.xml", ssXml, errOut) &&
              addZipEntry(za, "xl/styles.xml", stylesXml, errOut);

    for (int s = 0; ok && s < sheetXmls.size(); ++s) {
        const std::string entry = QStringLiteral("xl/worksheets/sheet%1.xml").arg(s + 1).toStdString();
        ok = addZipEntry(za, entry.c_str(), sheetXmls[s], errOut);
    }

    if (!ok) {
        zip_discard(za);
        return false;
    }
    if (zip_close(za) != 0) {
        errOut = QStringLiteral("Failed to finalize XLSX archive: %1").arg(QString::fromUtf8(zip_strerror(za)));
        return false;
    }
    return true;
}

bool loadXlsx(const QString &path, Workbook &wb, QString &errOut) {
    int zipErr = 0;
    zip_t *za = zip_open(path.toUtf8().constData(), ZIP_RDONLY, &zipErr);
    if (!za) {
        errOut = QStringLiteral("Cannot open XLSX file (zip error %1)").arg(zipErr);
        return false;
    }

    // 1. sharedStrings
    QStringList sharedStrings;
    QByteArray ssData;
    if (readZipEntry(za, "xl/sharedStrings.xml", ssData)) {
        pugi::xml_document doc;
        if (doc.load_buffer(ssData.constData(), static_cast<size_t>(ssData.size()))) {
            for (auto si : doc.child("sst").children("si")) {
                QString text;
                if (auto t = si.child("t")) {
                    text = QString::fromUtf8(t.text().get());
                } else {
                    for (auto r : si.children("r")) {
                        text += QString::fromUtf8(r.child("t").text().get());
                    }
                }
                sharedStrings.push_back(text);
            }
        }
    }

    // 2. styles
    QVector<CellStyle> parsedStyles;
    QByteArray stData;
    if (readZipEntry(za, "xl/styles.xml", stData)) {
        pugi::xml_document doc;
        if (doc.load_buffer(stData.constData(), static_cast<size_t>(stData.size()))) {
            auto root = doc.child("styleSheet");
            QHash<int, QString> numFmtCodes;
            for (auto nf : root.child("numFmts").children("numFmt")) {
                numFmtCodes.insert(nf.attribute("numFmtId").as_int(),
                                   QString::fromUtf8(nf.attribute("formatCode").as_string()));
            }
            struct FontRec {
                QString name;
                int size = 11;
                bool bold = false;
                bool italic = false;
                bool underline = false;
                QColor color;
            };
            QVector<FontRec> fontRecs;
            for (auto fn : root.child("fonts").children("font")) {
                FontRec fr;
                fr.bold = bool(fn.child("b"));
                fr.italic = bool(fn.child("i"));
                fr.underline = bool(fn.child("u"));
                if (auto sz = fn.child("sz")) fr.size = sz.attribute("val").as_int(11);
                if (auto nm = fn.child("name")) fr.name = QString::fromUtf8(nm.attribute("val").as_string());
                if (auto col = fn.child("color")) {
                    if (auto rgb = col.attribute("rgb"))
                        fr.color = argbHexToColor(QString::fromUtf8(rgb.as_string()));
                }
                fontRecs.push_back(fr);
            }
            QVector<QColor> fillColors;
            for (auto fl : root.child("fills").children("fill")) {
                auto pf = fl.child("patternFill");
                if (QString::fromUtf8(pf.attribute("patternType").as_string()) == QStringLiteral("solid")) {
                    fillColors.push_back(argbHexToColor(QString::fromUtf8(pf.child("fgColor").attribute("rgb").as_string())));
                } else {
                    fillColors.push_back(QColor());
                }
            }
            QVector<bool> borderFlags;
            for (auto bd : root.child("borders").children("border")) {
                const bool hasAny = bd.child("left").attribute("style") ||
                                    bd.child("right").attribute("style") ||
                                    bd.child("top").attribute("style") ||
                                    bd.child("bottom").attribute("style");
                borderFlags.push_back(hasAny);
            }
            for (auto xf : root.child("cellXfs").children("xf")) {
                CellStyle st;
                const int nfId = xf.attribute("numFmtId").as_int(0);
                const int fId = xf.attribute("fontId").as_int(0);
                const int flId = xf.attribute("fillId").as_int(0);
                const int bId = xf.attribute("borderId").as_int(0);
                st.numFmt = detectNumFmtFromCode(numFmtCodes.value(nfId), nfId, st.decimals);
                if (fId >= 0 && fId < fontRecs.size()) {
                    const auto &fr = fontRecs[fId];
                    if (fr.name != QStringLiteral("Calibri")) st.fontFamily = fr.name;
                    st.fontSize = fr.size > 0 ? fr.size : 11;
                    st.bold = fr.bold;
                    st.italic = fr.italic;
                    st.underline = fr.underline;
                    st.textColor = fr.color;
                }
                if (flId >= 0 && flId < fillColors.size())
                    st.bgColor = fillColors[flId];
                if (bId >= 0 && bId < borderFlags.size())
                    st.border = borderFlags[bId];
                if (auto al = xf.child("alignment")) {
                    const QString h = QString::fromUtf8(al.attribute("horizontal").as_string());
                    if (h == QStringLiteral("left")) st.hAlign = HAlign::Left;
                    else if (h == QStringLiteral("center")) st.hAlign = HAlign::Center;
                    else if (h == QStringLiteral("right")) st.hAlign = HAlign::Right;
                }
                parsedStyles.push_back(st);
            }
        }
    }

    // 3. workbook relationships (rId -> target path)
    QHash<QString, QString> relTargets;
    QByteArray relsData;
    if (readZipEntry(za, "xl/_rels/workbook.xml.rels", relsData)) {
        pugi::xml_document doc;
        if (doc.load_buffer(relsData.constData(), static_cast<size_t>(relsData.size()))) {
            for (auto rel : doc.child("Relationships").children("Relationship")) {
                QString target = QString::fromUtf8(rel.attribute("Target").as_string());
                if (target.startsWith(QLatin1Char('/')))
                    target = target.mid(1);
                else if (!target.startsWith(QStringLiteral("xl/")))
                    target = QStringLiteral("xl/") + target;
                relTargets.insert(QString::fromUtf8(rel.attribute("Id").as_string()), target);
            }
        }
    }

    // 4. workbook sheet list
    QByteArray wbData;
    if (!readZipEntry(za, "xl/workbook.xml", wbData)) {
        zip_close(za);
        errOut = QStringLiteral("Invalid XLSX: missing xl/workbook.xml");
        return false;
    }
    pugi::xml_document wbDoc;
    if (!wbDoc.load_buffer(wbData.constData(), static_cast<size_t>(wbData.size()))) {
        zip_close(za);
        errOut = QStringLiteral("Invalid XLSX: malformed xl/workbook.xml");
        return false;
    }

    QVector<QPair<QString, QString>> sheetEntries;
    for (auto sn : wbDoc.child("workbook").child("sheets").children("sheet")) {
        const QString name = QString::fromUtf8(sn.attribute("name").as_string("Sheet"));
        const QString rid = QString::fromUtf8(sn.attribute("r:id").as_string());
        QString target = relTargets.value(rid);
        if (target.isEmpty())
            target = QStringLiteral("xl/worksheets/sheet%1.xml").arg(sheetEntries.size() + 1);
        sheetEntries.push_back({name, target});
    }
    if (sheetEntries.isEmpty()) {
        zip_close(za);
        errOut = QStringLiteral("Invalid XLSX: no worksheets found");
        return false;
    }

    wb.resetNew(sheetEntries.first().first);
    for (int s = 1; s < sheetEntries.size(); ++s)
        wb.addSheet(sheetEntries[s].first);

    // 5. Parse each worksheet
    for (int s = 0; s < sheetEntries.size(); ++s) {
        QByteArray wsData;
        if (!readZipEntry(za, sheetEntries[s].second.toStdString(), wsData))
            continue;
        pugi::xml_document wsDoc;
        if (!wsDoc.load_buffer(wsData.constData(), static_cast<size_t>(wsData.size())))
            continue;
        Sheet &sh = wb.sheet(s);
        auto wsNode = wsDoc.child("worksheet");

        for (auto colNode : wsNode.child("cols").children("col")) {
            const int cMin = colNode.attribute("min").as_int(1) - 1;
            const int cMax = colNode.attribute("max").as_int(1) - 1;
            const double w = colNode.attribute("width").as_double(0);
            if (w > 0) {
                const int px = std::clamp(static_cast<int>(std::round(w * 7.2)), 40, 480);
                for (int c = cMin; c <= std::min(cMax, cMin + 20); ++c)
                    sh.colWidths.insert(c, px);
            }
        }

        for (auto rowNode : wsNode.child("sheetData").children("row")) {
            const int rIdx = rowNode.attribute("r").as_int(1) - 1;
            const double ht = rowNode.attribute("ht").as_double(0);
            if (ht > 0 && rowNode.attribute("customHeight").as_bool(false))
                sh.rowHeights.insert(rIdx, std::clamp(static_cast<int>(std::round(ht / 0.75)), 18, 120));

            for (auto cNode : rowNode.children("c")) {
                const auto addr = parseAddress(QString::fromUtf8(cNode.attribute("r").as_string()));
                if (!addr.has_value())
                    continue;
                CellData &cd = sh.cellRef(addr->row, addr->col);
                if (auto sAttr = cNode.attribute("s")) {
                    const int sId = sAttr.as_int(-1);
                    if (sId >= 0 && sId < parsedStyles.size()) {
                        cd.style = parsedStyles[sId];
                        cd.hasStyle = !cd.style.isDefault();
                    }
                }
                const QString type = QString::fromUtf8(cNode.attribute("t").as_string());
                if (auto fNode = cNode.child("f")) {
                    const QString fText = QString::fromUtf8(fNode.text().get());
                    if (!fText.isEmpty())
                        cd.rawInput = QLatin1Char('=') + fText;
                }
                if (cd.rawInput.isEmpty()) {
                    if (type == QStringLiteral("s")) {
                        const int idx = cNode.child("v").text().as_int(-1);
                        if (idx >= 0 && idx < sharedStrings.size()) {
                            cd.rawInput = sharedStrings[idx];
                            cd.computed = sharedStrings[idx];
                        }
                    } else if (type == QStringLiteral("inlineStr")) {
                        QString t = QString::fromUtf8(cNode.child("is").child("t").text().get());
                        cd.rawInput = t;
                        cd.computed = t;
                    } else if (type == QStringLiteral("str")) {
                        QString t = QString::fromUtf8(cNode.child("v").text().get());
                        cd.rawInput = t;
                        cd.computed = t;
                    } else if (type == QStringLiteral("b")) {
                        const bool bv = (cNode.child("v").text().as_int(0) != 0);
                        cd.rawInput = bv ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                        cd.computed = bv;
                    } else if (auto vNode = cNode.child("v")) {
                        const QString vText = QString::fromUtf8(vNode.text().get());
                        if (!vText.isEmpty()) {
                            bool ok = false;
                            const double num = vText.toDouble(&ok);
                            if (ok) {
                                cd.rawInput = vText;
                                cd.computed = num;
                            } else {
                                cd.rawInput = vText;
                                cd.computed = vText;
                            }
                        }
                    }
                }
                sh.removeEmptyCell(addr->row, addr->col);
            }
        }
    }

    zip_close(za);
    wb.setActiveSheetIndex(0);
    wb.recalculateAll();
    wb.setFilePath(path);
    wb.setDirty(false);
    wb.clearHistory();
    return true;
}

bool isLibreOfficeAvailable() {
    return !QStandardPaths::findExecutable(QStringLiteral("libreoffice")).isEmpty();
}

static bool runLibreOfficeConvert(const QString &srcPath, const QString &outDir,
                                  const QString &targetFormat, QString &errOut) {
    const QString lo = QStandardPaths::findExecutable(QStringLiteral("libreoffice"));
    if (lo.isEmpty()) {
        errOut = QStringLiteral("LibreOffice not found for ODS conversion.");
        return false;
    }
    QTemporaryDir profileDir;
    QStringList args;
    args << QStringLiteral("--headless")
         << QStringLiteral("--norestore")
         << QStringLiteral("-env:UserInstallation=%1").arg(QUrl::fromLocalFile(profileDir.path()).toString())
         << QStringLiteral("--convert-to") << targetFormat
         << QStringLiteral("--outdir") << outDir
         << srcPath;

    QProcess proc;
    proc.start(lo, args);
    if (!proc.waitForFinished(30000)) {
        proc.kill();
        errOut = QStringLiteral("LibreOffice conversion timed out.");
        return false;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        errOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        if (errOut.isEmpty())
            errOut = QStringLiteral("LibreOffice exited with code %1").arg(proc.exitCode());
        return false;
    }
    return true;
}

bool loadOds(const QString &path, Workbook &wb, QString &errOut) {
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        errOut = QStringLiteral("Failed to create temp directory.");
        return false;
    }
    if (!runLibreOfficeConvert(path, tmp.path(), QStringLiteral("xlsx"), errOut))
        return false;
    const QString converted = tmp.path() + QLatin1Char('/') + QFileInfo(path).completeBaseName() + QStringLiteral(".xlsx");
    if (!QFileInfo::exists(converted)) {
        errOut = QStringLiteral("Converted XLSX missing after LibreOffice ODS import.");
        return false;
    }
    if (!loadXlsx(converted, wb, errOut))
        return false;
    wb.setFilePath(path);
    wb.setDirty(false);
    return true;
}

bool saveOds(const QString &path, const Workbook &wb, QString &errOut) {
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        errOut = QStringLiteral("Failed to create temp directory.");
        return false;
    }
    const QString tmpXlsx = tmp.path() + QLatin1Char('/') + QFileInfo(path).completeBaseName() + QStringLiteral(".xlsx");
    if (!saveXlsx(tmpXlsx, wb, errOut))
        return false;
    const QString outDir = QFileInfo(path).absolutePath();
    if (!runLibreOfficeConvert(tmpXlsx, outDir, QStringLiteral("ods"), errOut))
        return false;
    const QString produced = outDir + QLatin1Char('/') + QFileInfo(path).completeBaseName() + QStringLiteral(".ods");
    if (QFileInfo(produced).absoluteFilePath() != QFileInfo(path).absoluteFilePath() && QFileInfo::exists(produced)) {
        QFile::remove(path);
        QFile::rename(produced, path);
    }
    if (!QFileInfo::exists(path)) {
        errOut = QStringLiteral("ODS file was not produced.");
        return false;
    }
    return true;
}

bool exportPdf(const QString &path, const Workbook &wb, int sheetIdx, QString &errOut) {
    if (sheetIdx < 0 || sheetIdx >= wb.sheetCount()) {
        errOut = QStringLiteral("Invalid sheet index");
        return false;
    }
    const Sheet &sh = wb.sheet(sheetIdx);
    const int maxR = std::max(0, sh.maxUsedRow());
    const int maxC = std::max(0, sh.maxUsedCol());
    const int colCount = maxC + 1;
    const int rowCount = maxR + 1;

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    QPageLayout layout(QPageSize(QPageSize::A4),
                       colCount >= 6 ? QPageLayout::Landscape : QPageLayout::Portrait,
                       QMarginsF(12, 12, 12, 14), QPageLayout::Millimeter);
    printer.setPageLayout(layout);

    QPainter painter(&printer);
    if (!painter.isActive()) {
        errOut = QStringLiteral("Unable to initialize PDF painter.");
        return false;
    }

    const QRect pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
    const double dpiScale = printer.resolution() / 96.0;
    const int titleH = static_cast<int>(38 * dpiScale);
    const int footerH = static_cast<int>(24 * dpiScale);
    const int headerH = static_cast<int>(26 * dpiScale);
    const int rowNumW = static_cast<int>(38 * dpiScale);

    // Compute scaled column widths to fit page width
    double totalRawW = 38.0;
    for (int c = 0; c < colCount; ++c)
        totalRawW += sh.colWidth(c);
    const double fitRatio = std::min(1.35, (pageRect.width() / dpiScale) / std::max(1.0, totalRawW));

    QVector<int> colPx(colCount);
    for (int c = 0; c < colCount; ++c)
        colPx[c] = static_cast<int>(std::round(sh.colWidth(c) * fitRatio * dpiScale));
    const int scaledRowNumW = static_cast<int>(std::round(rowNumW * std::min(1.0, fitRatio)));

    const int availH = pageRect.height() - titleH - footerH - headerH;
    QVector<int> rowPx(rowCount);
    for (int r = 0; r < rowCount; ++r)
        rowPx[r] = static_cast<int>(std::round(sh.rowHeight(r) * std::max(0.8, std::min(1.1, fitRatio)) * dpiScale));

    // Paginate rows
    QVector<QPair<int, int>> pages;
    int rStart = 0;
    while (rStart < rowCount) {
        int used = 0;
        int rEnd = rStart;
        while (rEnd < rowCount && (used + rowPx[rEnd] <= availH || rEnd == rStart)) {
            used += rowPx[rEnd];
            ++rEnd;
        }
        pages.push_back({rStart, rEnd});
        rStart = rEnd;
    }
    if (pages.isEmpty())
        pages.push_back({0, 1});

    const QString dateStr = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    for (int pIdx = 0; pIdx < pages.size(); ++pIdx) {
        if (pIdx > 0)
            printer.newPage();

        // White print-friendly header & body
        painter.fillRect(0, 0, pageRect.width(), pageRect.height(), Qt::white);

        // Title bar
        QFont tf(QStringLiteral("DejaVu Sans"), 13, QFont::Bold);
        painter.setFont(tf);
        painter.setPen(QColor(QStringLiteral("#0F172A")));
        painter.drawText(QRect(0, 0, pageRect.width() * 3 / 4, titleH),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("OmaGrid — %1").arg(sh.name));
        QFont sf(QStringLiteral("DejaVu Sans"), 8);
        painter.setFont(sf);
        painter.setPen(QColor(QStringLiteral("#64748B")));
        painter.drawText(QRect(pageRect.width() / 2, 0, pageRect.width() / 2, titleH),
                         Qt::AlignRight | Qt::AlignVCenter, dateStr);

        // Table column header
        int y = titleH;
        int x = 0;
        painter.fillRect(0, y, scaledRowNumW, headerH, QColor(QStringLiteral("#E2E8F0")));
        painter.setPen(QColor(QStringLiteral("#94A3B8")));
        painter.drawRect(0, y, scaledRowNumW, headerH);
        x += scaledRowNumW;
        QFont hf(QStringLiteral("DejaVu Sans"), 8, QFont::Bold);
        painter.setFont(hf);
        for (int c = 0; c < colCount; ++c) {
            QRect hr(x, y, colPx[c], headerH);
            painter.fillRect(hr, QColor(QStringLiteral("#E2E8F0")));
            painter.setPen(QColor(QStringLiteral("#94A3B8")));
            painter.drawRect(hr);
            painter.setPen(QColor(QStringLiteral("#1E293B")));
            painter.drawText(hr, Qt::AlignCenter, colToLetters(c));
            x += colPx[c];
        }
        y += headerH;

        // Data rows
        const int r0 = pages[pIdx].first;
        const int r1 = pages[pIdx].second;
        for (int r = r0; r < r1; ++r) {
            const int rh = rowPx[r];
            x = 0;
            QRect nr(0, y, scaledRowNumW, rh);
            painter.fillRect(nr, QColor(QStringLiteral("#F1F5F9")));
            painter.setPen(QColor(QStringLiteral("#CBD5E1")));
            painter.drawRect(nr);
            painter.setPen(QColor(QStringLiteral("#475569")));
            painter.setFont(sf);
            painter.drawText(nr, Qt::AlignCenter, QString::number(r + 1));
            x += scaledRowNumW;

            for (int c = 0; c < colCount; ++c) {
                QRect cr(x, y, colPx[c], rh);
                const CellData *cd = sh.findCell(r, c);
                if (cd && cd->style.bgColor.isValid()) {
                    // Convert very dark studio backgrounds to subtle light print tint
                    QColor bg = cd->style.bgColor;
                    if (bg.lightness() < 90)
                        bg = QColor(QStringLiteral("#F8FAFC"));
                    painter.fillRect(cr, bg);
                }
                painter.setPen(QPen(QColor(cd && cd->style.border ? "#64748B" : "#CBD5E1"), 1));
                painter.drawRect(cr);

                if (cd && !cd->rawInput.isEmpty()) {
                    QFont cf(cd->style.fontFamily.isEmpty() ? QStringLiteral("DejaVu Sans") : cd->style.fontFamily,
                             std::max(7, static_cast<int>(std::round(cd->style.fontSize * 0.82 * std::min(1.0, fitRatio)))));
                    cf.setBold(cd->style.bold);
                    cf.setItalic(cd->style.italic);
                    cf.setUnderline(cd->style.underline);
                    painter.setFont(cf);

                    QColor fg = cd->style.textColor.isValid() ? cd->style.textColor : QColor(QStringLiteral("#0F172A"));
                    // Ensure crisp readability on white paper
                    if (fg.lightness() > 175)
                        fg = QColor(QStringLiteral("#0F172A"));
                    if (std::holds_alternative<CellError>(cd->computed))
                        fg = QColor(QStringLiteral("#DC2626"));
                    painter.setPen(fg);

                    Qt::Alignment al = Qt::AlignVCenter;
                    switch (cd->style.hAlign) {
                    case HAlign::Left:   al |= Qt::AlignLeft; break;
                    case HAlign::Center: al |= Qt::AlignHCenter; break;
                    case HAlign::Right:  al |= Qt::AlignRight; break;
                    case HAlign::Auto:
                        al |= std::holds_alternative<double>(cd->computed) ? Qt::AlignRight : Qt::AlignLeft;
                        break;
                    }
                    const int pad = static_cast<int>(5 * dpiScale);
                    painter.drawText(cr.adjusted(pad, 0, -pad, 0), al,
                                     formatCellValue(cd->computed, cd->style));
                }
                x += colPx[c];
            }
            y += rh;
        }

        // Footer
        painter.setFont(sf);
        painter.setPen(QColor(QStringLiteral("#64748B")));
        const QString pageLabel = I18n::instance().isRo()
                                      ? QStringLiteral("Pagina %1 / %2").arg(pIdx + 1).arg(pages.size())
                                      : QStringLiteral("Page %1 / %2").arg(pIdx + 1).arg(pages.size());
        painter.drawText(QRect(0, pageRect.height() - footerH, pageRect.width(), footerH),
                         Qt::AlignRight | Qt::AlignVCenter, pageLabel);
    }

    painter.end();
    return QFileInfo::exists(path) && QFileInfo(path).size() > 0;
}

} // namespace omagrid::io
