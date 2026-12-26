#include "local_ai.hpp"
#include "formula_engine.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QProcess>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace omagrid {

namespace {

QString inferColumnRange(const Sheet &sh, int col) {
    int firstNum = -1;
    int lastNum = -1;
    for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
        if (keyCol(it.key()) != col)
            continue;
        if (std::holds_alternative<double>(it.value().computed)) {
            const int r = keyRow(it.key());
            // Skip trailing TOTAL row if labeled in col 0
            if (const CellData *lbl = sh.findCell(r, 0)) {
                if (lbl->rawInput.trimmed().startsWith(QStringLiteral("TOTAL"), Qt::CaseInsensitive))
                    continue;
            }
            if (firstNum < 0 || r < firstNum) firstNum = r;
            if (r > lastNum) lastNum = r;
        }
    }
    if (firstNum < 0)
        return QStringLiteral("%1%2:%1%3").arg(colToLetters(col)).arg(2).arg(10);
    return QStringLiteral("%1%2:%1%3").arg(colToLetters(col)).arg(firstNum + 1).arg(lastNum + 1);
}

QString inferColumnAnyRange(const Sheet &sh, int col) {
    int firstR = -1;
    int lastR = -1;
    for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
        if (keyCol(it.key()) != col || it.value().rawInput.isEmpty())
            continue;
        const int r = keyRow(it.key());
        if (firstR < 0 || r < firstR) firstR = r;
        if (r > lastR) lastR = r;
    }
    if (firstR < 0)
        return QStringLiteral("%1%2:%1%3").arg(colToLetters(col)).arg(2).arg(20);
    // Skip header row if >1 row
    if (lastR > firstR) {
        if (const CellData *hc = sh.findCell(firstR, col)) {
            if (std::holds_alternative<QString>(hc->computed))
                ++firstR;
        }
    }
    return QStringLiteral("%1%2:%1%3").arg(colToLetters(col)).arg(firstR + 1).arg(lastR + 1);
}

QString stripDiacriticsLower(const QString &s) {
    QString out = s.toLower();
    out.replace(QChar(0x0103), QLatin1Char('a')); // ă
    out.replace(QChar(0x00E2), QLatin1Char('a')); // â
    out.replace(QChar(0x00EE), QLatin1Char('i')); // î
    out.replace(QChar(0x0219), QLatin1Char('s')); // ș
    out.replace(QChar(0x015F), QLatin1Char('s')); // ş
    out.replace(QChar(0x021B), QLatin1Char('t')); // ț
    out.replace(QChar(0x0163), QLatin1Char('t')); // ţ
    return out;
}

bool containsAny(const QString &hay, std::initializer_list<const char *> needles) {
    for (const char *n : needles) {
        if (hay.contains(QLatin1String(n)))
            return true;
    }
    return false;
}

QString extractRangeOrColumn(const QString &rawPrompt, const Sheet &sh, const CellAddr &active, bool numericOnly = true) {
    // 1. Explicit range like A2:B10 or b2:b20
    static const QRegularExpression rangeRe(QStringLiteral(R"(([A-Za-z]{1,3}\$?[0-9]+)\s*:\s*([A-Za-z]{1,3}\$?[0-9]+))"));
    if (auto m = rangeRe.match(rawPrompt); m.hasMatch()) {
        return m.captured(1).toUpper() + QLatin1Char(':') + m.captured(2).toUpper();
    }
    // 2. Explicit column mention: "coloana B", "coloanei C", "col D", "column E", "din B"
    static const QRegularExpression colWordRe(
        QStringLiteral(R"((?:coloan[aăei]+|column|col\.?|din|of|in)\s+([A-Za-z]{1,2})\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if (auto m = colWordRe.match(rawPrompt); m.hasMatch()) {
        const int col = lettersToCol(m.captured(1).toUpper());
        if (col >= 0)
            return numericOnly ? inferColumnRange(sh, col) : inferColumnAnyRange(sh, col);
    }
    // 3. Explicit row mention: "randul 5", "row 5"
    static const QRegularExpression rowWordRe(
        QStringLiteral(R"((?:rand(?:ul)?|linie|row)\s+([0-9]+)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    if (auto m = rowWordRe.match(rawPrompt); m.hasMatch()) {
        const int row1 = m.captured(1).toInt();
        const int maxC = std::max(1, sh.maxUsedCol());
        return QStringLiteral("A%1:%2%1").arg(row1).arg(colToLetters(maxC));
    }
    // 4. Fallback: active column above active cell or inferred
    if (active.row > 0)
        return QStringLiteral("%1%2:%1%3").arg(colToLetters(active.col)).arg(1).arg(active.row);
    return numericOnly ? inferColumnRange(sh, active.col) : inferColumnAnyRange(sh, active.col);
}

QString extractFirstCell(const QString &rawPrompt, const CellAddr &active) {
    static const QRegularExpression cellRe(QStringLiteral(R"(\b([A-Za-z]{1,3}\$?[0-9]+)\b)"));
    if (auto m = cellRe.match(rawPrompt); m.hasMatch())
        return m.captured(1).toUpper();
    return formatAddress(active.row, active.col);
}

QStringList extractAllCells(const QString &rawPrompt) {
    static const QRegularExpression cellRe(QStringLiteral(R"(\b([A-Za-z]{1,3}\$?[0-9]+)\b)"));
    QStringList out;
    auto it = cellRe.globalMatch(rawPrompt);
    while (it.hasNext())
        out.push_back(it.next().captured(1).toUpper());
    return out;
}

} // namespace

OmarchyStatus LocalAiEngine::detectOmarchyModels() {
    OmarchyStatus st;
    const QStringList candidates = {
        QStringLiteral("/usr/bin/omarchy"),
        QDir::homePath() + QStringLiteral("/.local/bin/omarchy")
    };
    for (const QString &bin : candidates) {
        if (QFileInfo(bin).isExecutable()) {
            st.binaryFound = true;
            st.binaryPath = bin;
            break;
        }
    }
    if (!st.binaryFound) {
        st.summary = QStringLiteral("not installed");
        return st;
    }
    st.summary = QFileInfo(st.binaryPath).fileName();
    return st;
}

GeneratedFormula LocalAiEngine::generateFormula(const QString &prompt,
                                                  const Workbook &wb,
                                                  int sheetIdx,
                                                  const CellAddr &activeAddr,
                                                  Lang lang) {
    GeneratedFormula res;
    const QString raw = prompt.trimmed();
    if (raw.isEmpty()) {
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Introdu o cerință pentru generarea formulei.")
                              : QStringLiteral("Enter a prompt to generate a formula.");
        return res;
    }
    const QString norm = stripDiacriticsLower(raw);
    const Sheet &sh = wb.sheet(std::clamp(sheetIdx, 0, wb.sheetCount() - 1));

    // IF / DACĂ pattern: "dacă B2 > 100 atunci Mare altfel Mic"
    static const QRegularExpression ifRe(
        QStringLiteral(R"((?:daca|if)\s+(.+?)\s+(?:atunci|then)\s+(.+?)(?:\s+(?:altfel|else)\s+(.+))?$)"),
        QRegularExpression::CaseInsensitiveOption);
    if (auto m = ifRe.match(norm); m.hasMatch()) {
        QString cond = m.captured(1).trimmed();
        // Extract original-case true/false values
        auto rawM = QRegularExpression(
                        QStringLiteral(R"((?:dac[aă]|if)\s+.+?\s+(?:atunci|then)\s+(.+?)(?:\s+(?:altfel|else)\s+(.+))?$)"),
                        QRegularExpression::CaseInsensitiveOption)
                        .match(raw);
        QString tVal = rawM.hasMatch() ? rawM.captured(1).trimmed() : m.captured(2).trimmed();
        QString fVal = (rawM.hasMatch() && rawM.lastCapturedIndex() >= 2 && !rawM.captured(2).isEmpty())
                           ? rawM.captured(2).trimmed()
                           : QStringLiteral("\"\"");
        // Uppercase cell refs in condition
        cond.replace(QRegularExpression(QStringLiteral(R"(\b([a-z]{1,2}\$?[0-9]+)\b)")),
                     QStringLiteral("\\1"));
        static const QRegularExpression upRe(QStringLiteral(R"(\b([a-z]{1,2})(\$?[0-9]+)\b)"));
        QString condFixed;
        int last = 0;
        auto cit = upRe.globalMatch(cond);
        while (cit.hasNext()) {
            auto cm = cit.next();
            condFixed += cond.mid(last, cm.capturedStart(0) - last);
            condFixed += cm.captured(1).toUpper() + cm.captured(2);
            last = cm.capturedEnd(0);
        }
        condFixed += cond.mid(last);
        condFixed.replace(QRegularExpression(QStringLiteral(R"(\s*([<>=!]+)\s*)")), QStringLiteral("\\1"));

        auto quoteIfText = [](const QString &v) -> QString {
            QString t = v.trimmed();
            if (t.isEmpty()) return QStringLiteral("\"\"");
            if (t.startsWith(QLatin1Char('"')) && t.endsWith(QLatin1Char('"'))) return t;
            bool ok = false;
            t.toDouble(&ok);
            if (ok) return t;
            if (parseAddress(t).has_value()) return t.toUpper();
            return QLatin1Char('"') + t + QLatin1Char('"');
        };
        res.ok = true;
        res.formula = QStringLiteral("=IF(%1,%2,%3)").arg(condFixed, quoteIfText(tVal), quoteIfText(fVal));
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Formulă condițională IF generată local.")
                              : QStringLiteral("Conditional IF formula generated locally.");
        return res;
    }

    // TVA / VAT pattern
    if (containsAny(norm, {"tva", "vat"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        static const QRegularExpression pctRe(QStringLiteral(R"((\d+(?:[.,]\d+)?)\s*%)"));
        double rate = 19.0;
        if (auto pm = pctRe.match(raw); pm.hasMatch())
            tryParseDouble(pm.captured(1), rate);
        res.ok = true;
        if (containsAny(norm, {"total", "cu tva", "inclusiv", "with vat", "gross"})) {
            res.formula = QStringLiteral("=ROUND(%1*%2,2)").arg(cell, QString::number(1.0 + rate / 100.0, 'g', 6));
        } else {
            res.formula = QStringLiteral("=ROUND(%1*%2,2)").arg(cell, QString::number(rate / 100.0, 'g', 6));
        }
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Calcul TVA %1% pentru celula %2.").arg(rate).arg(cell)
                              : QStringLiteral("VAT %1% calculation for cell %2.").arg(rate).arg(cell);
        return res;
    }

    // Growth / percentage change
    if (containsAny(norm, {"crestere", "evolutie", "variatie", "growth", "change"})) {
        const QStringList cells = extractAllCells(raw);
        if (cells.size() >= 2) {
            res.ok = true;
            res.formula = QStringLiteral("=(%1-%2)/%2").arg(cells[1], cells[0]);
            res.explanation = (lang == Lang::RO)
                                  ? QStringLiteral("Variație procentuală între %1 și %2.").arg(cells[0], cells[1])
                                  : QStringLiteral("Percentage change from %1 to %2.").arg(cells[0], cells[1]);
            return res;
        }
    }

    // SUM
    if (containsAny(norm, {"suma", "sum ", "sum(", "total", "aduna", "insumeaza", "add up"}) || norm == QStringLiteral("sum")) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=SUM(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Suma valorilor numerice din intervalul %1.").arg(rg)
                              : QStringLiteral("Sum of numeric values in range %1.").arg(rg);
        return res;
    }

    // AVERAGE
    if (containsAny(norm, {"media", "medie", "average", "avg", "mean"})) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=AVERAGE(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Media aritmetică pentru intervalul %1.").arg(rg)
                              : QStringLiteral("Arithmetic average for range %1.").arg(rg);
        return res;
    }

    // MEDIAN
    if (containsAny(norm, {"mediana", "median"})) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=MEDIAN(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Mediana valorilor din %1.").arg(rg)
                              : QStringLiteral("Median value of %1.").arg(rg);
        return res;
    }

    // MAX
    if (containsAny(norm, {"maxim", "max ", "max(", "cel mai mare", "highest", "largest"}) || norm == QStringLiteral("max")) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=MAX(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Valoarea maximă din %1.").arg(rg)
                              : QStringLiteral("Maximum value in %1.").arg(rg);
        return res;
    }

    // MIN
    if (containsAny(norm, {"minim", "min ", "min(", "cel mai mic", "lowest", "smallest"}) || norm == QStringLiteral("min")) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=MIN(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Valoarea minimă din %1.").arg(rg)
                              : QStringLiteral("Minimum value in %1.").arg(rg);
        return res;
    }

    // COUNT / COUNTA
    if (containsAny(norm, {"numara", "cate ", "count", "numar celule"})) {
        const bool nonEmpty = containsAny(norm, {"nevide", "completate", "text", "non-empty", "counta", "toate", "celule"});
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, !nonEmpty);
        res.ok = true;
        res.formula = QStringLiteral("=%1(%2)").arg(nonEmpty ? QStringLiteral("COUNTA") : QStringLiteral("COUNT"), rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Numără celulele %1 din %2.")
                                    .arg(nonEmpty ? QStringLiteral("completate") : QStringLiteral("numerice"), rg)
                              : QStringLiteral("Counts %1 cells in %2.")
                                    .arg(nonEmpty ? QStringLiteral("non-empty") : QStringLiteral("numeric"), rg);
        return res;
    }

    // PRODUCT
    if (containsAny(norm, {"produs", "product", "inmulteste", "multiply"})) {
        const QString rg = extractRangeOrColumn(raw, sh, activeAddr, true);
        res.ok = true;
        res.formula = QStringLiteral("=PRODUCT(%1)").arg(rg);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Produsul numerelor din %1.").arg(rg)
                              : QStringLiteral("Product of numbers in %1.").arg(rg);
        return res;
    }

    // ROUND
    if (containsAny(norm, {"rotunj", "round"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        int dec = 2;
        static const QRegularExpression dRe(QStringLiteral(R"((\d+)\s*(?:zecimal|decimal))"));
        if (auto dm = dRe.match(norm); dm.hasMatch())
            dec = dm.captured(1).toInt();
        res.ok = true;
        res.formula = QStringLiteral("=ROUND(%1,%2)").arg(cell).arg(dec);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Rotunjește %1 la %2 zecimale.").arg(cell).arg(dec)
                              : QStringLiteral("Rounds %1 to %2 decimals.").arg(cell).arg(dec);
        return res;
    }

    // SQRT
    if (containsAny(norm, {"radical", "sqrt", "square root"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        res.ok = true;
        res.formula = QStringLiteral("=SQRT(%1)").arg(cell);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Rădăcina pătratică din %1.").arg(cell)
                              : QStringLiteral("Square root of %1.").arg(cell);
        return res;
    }

    // ABS
    if (containsAny(norm, {"absolut", "abs"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        res.ok = true;
        res.formula = QStringLiteral("=ABS(%1)").arg(cell);
        res.explanation = (lang == Lang::RO)
                              ? QStringLiteral("Valoarea absolută pentru %1.").arg(cell)
                              : QStringLiteral("Absolute value of %1.").arg(cell);
        return res;
    }

    // CONCAT
    if (containsAny(norm, {"concat", "combina", "uneste", "merge text"})) {
        const QStringList cells = extractAllCells(raw);
        if (cells.size() >= 2) {
            res.ok = true;
            res.formula = QStringLiteral("=CONCAT(%1,\" \",%2)").arg(cells[0], cells[1]);
        } else {
            const QString rg = extractRangeOrColumn(raw, sh, activeAddr, false);
            res.ok = true;
            res.formula = QStringLiteral("=CONCAT(%1)").arg(rg);
        }
        res.explanation = (lang == Lang::RO) ? QStringLiteral("Concatenează textul.") : QStringLiteral("Concatenates text.");
        return res;
    }

    // TODAY
    if (containsAny(norm, {"azi", "astazi", "today", "data curenta", "current date"})) {
        res.ok = true;
        res.formula = QStringLiteral("=TODAY()");
        res.explanation = (lang == Lang::RO) ? QStringLiteral("Returnează data curentă.") : QStringLiteral("Returns today's date.");
        return res;
    }

    // UPPER / LOWER / LEN
    if (containsAny(norm, {"majuscul", "upper"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        res.ok = true;
        res.formula = QStringLiteral("=UPPER(%1)").arg(cell);
        res.explanation = (lang == Lang::RO) ? QStringLiteral("Convertește la majuscule.") : QStringLiteral("Converts text to uppercase.");
        return res;
    }
    if (containsAny(norm, {"minuscul", "lower"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        res.ok = true;
        res.formula = QStringLiteral("=LOWER(%1)").arg(cell);
        res.explanation = (lang == Lang::RO) ? QStringLiteral("Convertește la minuscule.") : QStringLiteral("Converts text to lowercase.");
        return res;
    }
    if (containsAny(norm, {"lungime", "len", "caractere"})) {
        const QString cell = extractFirstCell(raw, activeAddr);
        res.ok = true;
        res.formula = QStringLiteral("=LEN(%1)").arg(cell);
        res.explanation = (lang == Lang::RO) ? QStringLiteral("Lungimea textului din %1.").arg(cell) : QStringLiteral("Character length of %1.").arg(cell);
        return res;
    }

    res.ok = false;
    res.explanation = trs("ai.no_formula");
    return res;
}

QString LocalAiEngine::analyzeTableHtml(const Workbook &wb,
                                        int sheetIdx,
                                        const CellRange &selection,
                                        bool useSelection,
                                        Lang lang) {
    const bool ro = (lang == Lang::RO);
    if (sheetIdx < 0 || sheetIdx >= wb.sheetCount())
        return {};
    const Sheet &sh = wb.sheet(sheetIdx);

    const int maxR = sh.maxUsedRow();
    const int maxC = sh.maxUsedCol();
    if (maxR < 0 || maxC < 0) {
        return QStringLiteral("<p style='color:#8B97A8;'>%1</p>")
            .arg(ro ? QStringLiteral("Foaia nu conține date de analizat.")
                    : QStringLiteral("Sheet contains no data to analyze."));
    }

    const int r0 = useSelection ? std::max(0, selection.top) : 0;
    const int c0 = useSelection ? std::max(0, selection.left) : 0;
    const int r1 = useSelection ? std::min(maxR, selection.bottom) : maxR;
    const int c1 = useSelection ? std::min(maxC, selection.right) : maxC;

    int filled = 0, empty = 0, formulas = 0, errors = 0;
    double totalRON = 0, totalEUR = 0, totalGBP = 0;
    bool hasRON = false, hasEUR = false, hasGBP = false;

    struct ColSummary {
        int col = 0;
        QString header;
        QVector<QPair<QString, double>> entries; // label, value
    };
    QVector<ColSummary> numCols;

    for (int c = c0; c <= c1; ++c) {
        ColSummary cs;
        cs.col = c;
        if (const CellData *hc = sh.findCell(r0, c))
            cs.header = formatCellValue(hc->computed, CellStyle{});
        if (cs.header.isEmpty())
            cs.header = colToLetters(c);

        for (int r = r0; r <= r1; ++r) {
            const CellData *cd = sh.findCell(r, c);
            if (!cd || cd->rawInput.isEmpty()) {
                ++empty;
                continue;
            }
            ++filled;
            if (cd->isFormula()) ++formulas;
            if (std::holds_alternative<CellError>(cd->computed)) ++errors;

            if (const auto *d = std::get_if<double>(&cd->computed)) {
                // Skip TOTAL summary rows from statistical skew
                bool isTotalRow = false;
                if (const CellData *lc = sh.findCell(r, c0)) {
                    if (lc->rawInput.trimmed().startsWith(QStringLiteral("TOTAL"), Qt::CaseInsensitive))
                        isTotalRow = true;
                }
                if (!isTotalRow) {
                    QString lbl = QStringLiteral("%1%2").arg(colToLetters(c)).arg(r + 1);
                    if (c > c0) {
                        if (const CellData *lc = sh.findCell(r, c0)) {
                            const QString s = formatCellValue(lc->computed, CellStyle{});
                            if (!s.isEmpty()) lbl = s;
                        }
                    }
                    cs.entries.push_back({lbl, *d});
                    if (cd->style.numFmt == NumberFormat::CurrencyRON) { totalRON += *d; hasRON = true; }
                    else if (cd->style.numFmt == NumberFormat::CurrencyEUR) { totalEUR += *d; hasEUR = true; }
                    else if (cd->style.numFmt == NumberFormat::CurrencyGBP) { totalGBP += *d; hasGBP = true; }
                }
            }
        }
        if (!cs.entries.isEmpty())
            numCols.push_back(std::move(cs));
    }

    QString html;
    html += QStringLiteral("<div style='font-size:11px;line-height:1.45;color:#E6ECF5;'>");
    html += QStringLiteral("<div style='color:#60A5FA;font-weight:700;margin-bottom:6px;'>%1 • %2</div>")
                .arg(sh.name.toHtmlEscaped(),
                     ro ? QStringLiteral("Raport Statistic Local") : QStringLiteral("Local Statistical Report"));

    html += QStringLiteral("<div style='background:#161C26;border:1px solid #222B38;border-radius:5px;padding:7px;margin-bottom:8px;'>");
    html += QStringLiteral("<b>%1:</b> %2 &nbsp;|&nbsp; <b>%3:</b> %4<br>")
                .arg(ro ? QStringLiteral("Celule completate") : QStringLiteral("Filled cells"))
                .arg(filled)
                .arg(ro ? QStringLiteral("Goale") : QStringLiteral("Missing"))
                .arg(empty);
    html += QStringLiteral("<b>%1:</b> %2 &nbsp;|&nbsp; <b>%3:</b> <span style='color:%4;'>%5</span>")
                .arg(ro ? QStringLiteral("Formule") : QStringLiteral("Formulas"))
                .arg(formulas)
                .arg(ro ? QStringLiteral("Erori") : QStringLiteral("Errors"),
                     errors > 0 ? QStringLiteral("#EF4444") : QStringLiteral("#22C55E"))
                .arg(errors);
    html += QStringLiteral("</div>");

    if (hasRON || hasEUR || hasGBP) {
        html += QStringLiteral("<div style='background:#161C26;border:1px solid #222B38;border-radius:5px;padding:7px;margin-bottom:8px;'>");
        html += QStringLiteral("<div style='color:#22C55E;font-weight:700;margin-bottom:3px;'>%1</div>")
                    .arg(ro ? QStringLiteral("Totaluri Valutare") : QStringLiteral("Currency Totals"));
        if (hasRON) html += QStringLiteral("RON: <b>%1 RON</b><br>").arg(formatPlainNumber(totalRON, 2));
        if (hasEUR) html += QStringLiteral("EUR: <b>%1 €</b><br>").arg(formatPlainNumber(totalEUR, 2));
        if (hasGBP) html += QStringLiteral("GBP: <b>£%1</b>").arg(formatPlainNumber(totalGBP, 2));
        html += QStringLiteral("</div>");
    }

    for (const ColSummary &cs : numCols) {
        QVector<double> vals;
        vals.reserve(cs.entries.size());
        double sum = 0.0;
        for (const auto &e : cs.entries) {
            vals.push_back(e.second);
            sum += e.second;
        }
        const int n = vals.size();
        const double mean = sum / n;
        double var = 0.0;
        for (double v : vals)
            var += (v - mean) * (v - mean);
        const double stdev = (n > 1) ? std::sqrt(var / (n - 1)) : 0.0;

        QVector<double> sorted = vals;
        std::sort(sorted.begin(), sorted.end());
        const double minV = sorted.first();
        const double maxV = sorted.last();
        const double median = (n % 2 == 1) ? sorted[n / 2] : 0.5 * (sorted[n / 2 - 1] + sorted[n / 2]);

        // Trend: compare first half vs second half
        QString trend = QStringLiteral("<span style='color:#8B97A8;'>→</span>");
        if (n >= 4) {
            const int half = n / 2;
            double a = 0, b = 0;
            for (int i = 0; i < half; ++i) a += vals[i];
            for (int i = half; i < n; ++i) b += vals[i];
            a /= half;
            b /= (n - half);
            if (b > a * 1.05) trend = QStringLiteral("<span style='color:#22C55E;'>↑</span>");
            else if (b < a * 0.95) trend = QStringLiteral("<span style='color:#EF4444;'>↓</span>");
        }

        // Outliers (> 2 sigma)
        int outliers = 0;
        if (stdev > 1e-9 && n >= 4) {
            for (double v : vals) {
                if (std::abs(v - mean) > 2.0 * stdev)
                    ++outliers;
            }
        }

        html += QStringLiteral("<div style='background:#161C26;border:1px solid #222B38;border-radius:5px;padding:7px;margin-bottom:8px;'>");
        html += QStringLiteral("<div style='font-weight:700;color:#E6ECF5;margin-bottom:3px;'>%1 (%2) %3</div>")
                    .arg(cs.header.toHtmlEscaped(), colToLetters(cs.col), trend);
        html += QStringLiteral("%1: <b>%2</b> | %3: <b>%4</b><br>")
                    .arg(ro ? QStringLiteral("Sumă") : QStringLiteral("Sum"), formatPlainNumber(sum, 2),
                         ro ? QStringLiteral("Medie") : QStringLiteral("Avg"), formatPlainNumber(mean, 2));
        html += QStringLiteral("Min: <b>%1</b> | Max: <b>%2</b><br>")
                    .arg(formatPlainNumber(minV, 2), formatPlainNumber(maxV, 2));
        html += QStringLiteral("%1: <b>%2</b> | σ: <b>%3</b>")
                    .arg(ro ? QStringLiteral("Mediană") : QStringLiteral("Median"), formatPlainNumber(median, 2),
                         formatPlainNumber(stdev, 2));
        if (outliers > 0) {
            html += QStringLiteral("<br><span style='color:#F59E0B;'>⚠ %1: %2</span>")
                        .arg(ro ? QStringLiteral("Valori atipice (>2σ)") : QStringLiteral("Outliers (>2σ)"))
                        .arg(outliers);
        }

        // Top 3 / Bottom 3
        if (cs.entries.size() >= 3) {
            QVector<QPair<QString, double>> ranked = cs.entries;
            std::sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) {
                return a.second > b.second;
            });
            QStringList top, bot;
            for (int i = 0; i < std::min(3, int(ranked.size())); ++i)
                top << QStringLiteral("%1 (%2)").arg(ranked[i].first.toHtmlEscaped(), formatPlainNumber(ranked[i].second, 1));
            for (int i = 0; i < std::min(3, int(ranked.size())); ++i) {
                const auto &it = ranked[ranked.size() - 1 - i];
                bot << QStringLiteral("%1 (%2)").arg(it.first.toHtmlEscaped(), formatPlainNumber(it.second, 1));
            }
            html += QStringLiteral("<div style='margin-top:4px;color:#8B97A8;font-size:10px;'>");
            html += QStringLiteral("<span style='color:#22C55E;'>Top 3:</span> %1<br>").arg(top.join(QStringLiteral(", ")));
            html += QStringLiteral("<span style='color:#F59E0B;'>Min 3:</span> %1").arg(bot.join(QStringLiteral(", ")));
            html += QStringLiteral("</div>");
        }
        html += QStringLiteral("</div>");
    }

    html += QStringLiteral("</div>");
    return html;
}

LocalAiPanel::LocalAiPanel(QWidget *parent) : QWidget(parent) {
    m_omarchy = LocalAiEngine::detectOmarchyModels();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    m_badgeLbl = new QLabel(trs("ai.badge"), this);
    m_badgeLbl->setStyleSheet(QStringLiteral(
        "background:#162133;border:1px solid #4F8CFF;border-radius:4px;"
        "padding:4px 8px;color:#60A5FA;font-weight:700;font-size:11px;"));
    root->addWidget(m_badgeLbl);

    m_statusLbl = new QLabel(this);
    m_statusLbl->setObjectName(QStringLiteral("mutedLabel"));
    m_statusLbl->setWordWrap(true);
    root->addWidget(m_statusLbl);

    // Generator card
    m_genTitle = new QLabel(trs("ai.gen_title"), this);
    m_genTitle->setStyleSheet(QStringLiteral("font-weight:700;color:#E6ECF5;margin-top:4px;"));
    root->addWidget(m_genTitle);

    m_promptEdit = new QLineEdit(this);
    m_promptEdit->setPlaceholderText(trs("ai.gen_placeholder"));
    root->addWidget(m_promptEdit);

    m_genBtn = new QPushButton(trs("ai.gen_btn"), this);
    m_genBtn->setObjectName(QStringLiteral("accentBtn"));
    root->addWidget(m_genBtn);

    m_resultLbl = new QLabel(this);
    m_resultLbl->setWordWrap(true);
    m_resultLbl->setStyleSheet(QStringLiteral(
        "background:#0B0E13;border:1px solid #222B38;border-radius:4px;"
        "padding:6px;font-family:'JetBrains Mono','DejaVu Sans Mono',monospace;font-size:11px;color:#22C55E;"));
    m_resultLbl->setVisible(false);
    root->addWidget(m_resultLbl);

    m_insertBtn = new QPushButton(trs("ai.insert_btn"), this);
    m_insertBtn->setVisible(false);
    root->addWidget(m_insertBtn);

    // Analyzer card
    m_anTitle = new QLabel(trs("ai.analyze_title"), this);
    m_anTitle->setStyleSheet(QStringLiteral("font-weight:700;color:#E6ECF5;margin-top:6px;"));
    root->addWidget(m_anTitle);

    m_anBtn = new QPushButton(trs("ai.analyze_btn"), this);
    root->addWidget(m_anBtn);

    m_reportView = new QTextBrowser(this);
    m_reportView->setOpenExternalLinks(false);
    root->addWidget(m_reportView, 1);

    refreshBadge();

    connect(m_genBtn, &QPushButton::clicked, this, &LocalAiPanel::onGenerateClicked);
    connect(m_promptEdit, &QLineEdit::returnPressed, this, &LocalAiPanel::onGenerateClicked);
    connect(m_insertBtn, &QPushButton::clicked, this, [this]() {
        if (!m_lastFormula.isEmpty())
            emit insertFormulaRequested(m_lastFormula);
    });
    connect(m_anBtn, &QPushButton::clicked, this, &LocalAiPanel::runAnalysis);
}

void LocalAiPanel::setContext(Workbook *wb, CellAddr activeAddr, CellRange selection) {
    m_wb = wb;
    m_activeAddr = activeAddr;
    m_selection = selection;
}

void LocalAiPanel::refreshBadge() {
    m_badgeLbl->setText(trs("ai.badge"));
    if (m_omarchy.binaryFound) {
        m_statusLbl->setText(trs("ai.status_ready") + QStringLiteral(" • ") +
                             trs("ai.omarchy_found").arg(m_omarchy.binaryPath));
    } else {
        m_statusLbl->setText(trs("ai.status_ready") + QStringLiteral(" • ") + trs("ai.omarchy_none"));
    }
}

void LocalAiPanel::retranslate() {
    refreshBadge();
    m_genTitle->setText(trs("ai.gen_title"));
    m_promptEdit->setPlaceholderText(trs("ai.gen_placeholder"));
    m_genBtn->setText(trs("ai.gen_btn"));
    m_insertBtn->setText(trs("ai.insert_btn"));
    m_anTitle->setText(trs("ai.analyze_title"));
    m_anBtn->setText(trs("ai.analyze_btn"));
}

void LocalAiPanel::onGenerateClicked() {
    if (!m_wb)
        return;
    const QString prompt = m_promptEdit->text().trimmed();
    if (prompt.isEmpty()) {
        m_resultLbl->setStyleSheet(QStringLiteral(
            "background:#0B0E13;border:1px solid #F59E0B;border-radius:4px;padding:6px;color:#F59E0B;font-size:11px;"));
        m_resultLbl->setText(trs("ai.empty_prompt"));
        m_resultLbl->setVisible(true);
        m_insertBtn->setVisible(false);
        return;
    }
    const auto gen = LocalAiEngine::generateFormula(
        prompt, *m_wb, m_wb->activeSheetIndex(), m_activeAddr, I18n::instance().lang());
    m_resultLbl->setVisible(true);
    if (gen.ok) {
        m_lastFormula = gen.formula;
        m_resultLbl->setStyleSheet(QStringLiteral(
            "background:#0B0E13;border:1px solid #22C55E;border-radius:4px;"
            "padding:6px;font-family:'JetBrains Mono','DejaVu Sans Mono',monospace;font-size:11px;color:#22C55E;"));
        m_resultLbl->setText(gen.formula + QStringLiteral("\n") + gen.explanation);
        m_insertBtn->setVisible(true);
    } else {
        m_lastFormula.clear();
        m_resultLbl->setStyleSheet(QStringLiteral(
            "background:#0B0E13;border:1px solid #F59E0B;border-radius:4px;padding:6px;color:#F59E0B;font-size:11px;"));
        m_resultLbl->setText(gen.explanation);
        m_insertBtn->setVisible(false);
    }
}

void LocalAiPanel::runAnalysis() {
    if (!m_wb)
        return;
    const bool multiSel = (m_selection.bottom > m_selection.top || m_selection.right > m_selection.left);
    const QString html = LocalAiEngine::analyzeTableHtml(
        *m_wb, m_wb->activeSheetIndex(), m_selection, multiSel, I18n::instance().lang());
    m_reportView->setHtml(html);
}

} // namespace omagrid
