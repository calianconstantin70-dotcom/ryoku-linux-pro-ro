#include "workbook.hpp"
#include "formula_engine.hpp"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <limits>

namespace omagrid {

namespace {
QDate excelEpoch() {
    // Standard Excel 1900 epoch (adjusting for Lotus 1-2-3 leap-year bug)
    return QDate(1899, 12, 30);
}

QString shiftFormulaRefs(const QString &formula, int rowDelta, int colDelta, int pivotRow, int pivotCol) {
    if (!formula.startsWith(QLatin1Char('=')))
        return formula;
    static const QRegularExpression re(
        QStringLiteral(R"((?:'[^']+'!|[A-Za-z0-9_\p{L}]+!)?(\$?)([A-Z]{1,3})(\$?)([0-9]+))"),
        QRegularExpression::CaseInsensitiveOption);

    QString out;
    out.reserve(formula.size() + 8);
    int lastPos = 0;
    auto it = re.globalMatch(formula);
    while (it.hasNext()) {
        auto m = it.next();
        const int start = m.capturedStart(0);
        const int len = m.capturedLength(0);
        // Ignore matches inside string literals
        int quoteCount = 0;
        for (int i = 0; i < start; ++i) {
            if (formula[i] == QLatin1Char('"'))
                ++quoteCount;
        }
        if (quoteCount % 2 == 1)
            continue;
        // Ignore if preceded immediately by identifier char (e.g. LOG10)
        if (start > 0 && (formula[start - 1].isLetterOrNumber() || formula[start - 1] == QLatin1Char('_'))) {
            continue;
        }
        // Ignore if followed immediately by '(' (function name like A1())
        if (start + len < formula.size() && formula[start + len] == QLatin1Char('('))
            continue;

        out += QStringView(formula).mid(lastPos, start - lastPos);
        const QString full = m.captured(0);
        const int bang = full.indexOf(QLatin1Char('!'));
        const QString sheetPrefix = (bang >= 0) ? full.left(bang + 1) : QString();
        const bool absCol = !m.captured(1).isEmpty();
        const bool absRow = !m.captured(3).isEmpty();
        int c = lettersToCol(m.captured(2));
        int r = m.captured(4).toInt() - 1;

        if (sheetPrefix.isEmpty()) {
            if (rowDelta != 0 && r >= pivotRow)
                r += rowDelta;
            if (colDelta != 0 && c >= pivotCol)
                c += colDelta;
        }
        if (r < 0 || c < 0) {
            out += QStringLiteral("#REF!");
        } else {
            out += sheetPrefix + formatAddress(r, c, absCol, absRow);
        }
        lastPos = start + len;
    }
    out += QStringView(formula).mid(lastPos);
    return out;
}
} // namespace

bool CellStyle::isDefault() const {
    return fontFamily.isEmpty() && fontSize == 11 && !bold && !italic && !underline &&
           !textColor.isValid() && !bgColor.isValid() && hAlign == HAlign::Auto &&
           !border && numFmt == NumberFormat::General && decimals == 2;
}

QString colToLetters(int col) {
    if (col < 0)
        return {};
    QString out;
    int n = col;
    while (n >= 0) {
        out.prepend(QChar('A' + (n % 26)));
        n = (n / 26) - 1;
    }
    return out;
}

int lettersToCol(QStringView letters) {
    if (letters.isEmpty())
        return -1;
    int col = 0;
    for (QChar ch : letters) {
        const QChar u = ch.toUpper();
        if (u < QLatin1Char('A') || u > QLatin1Char('Z'))
            return -1;
        col = col * 26 + (u.unicode() - 'A' + 1);
    }
    return col - 1;
}

QString formatAddress(int row, int col, bool absCol, bool absRow) {
    QString s;
    if (absCol)
        s += QLatin1Char('$');
    s += colToLetters(col);
    if (absRow)
        s += QLatin1Char('$');
    s += QString::number(row + 1);
    return s;
}

std::optional<CellAddr> parseAddress(QStringView text) {
    QStringView s = text.trimmed();
    if (s.isEmpty())
        return std::nullopt;
    int i = 0;
    if (i < s.size() && s[i] == QLatin1Char('$'))
        ++i;
    const int colStart = i;
    while (i < s.size() && s[i].isLetter() && s[i].unicode() < 128)
        ++i;
    const QStringView colPart = s.mid(colStart, i - colStart);
    if (colPart.isEmpty() || colPart.size() > 3)
        return std::nullopt;
    if (i < s.size() && s[i] == QLatin1Char('$'))
        ++i;
    const int rowStart = i;
    while (i < s.size() && s[i].isDigit())
        ++i;
    if (i != s.size() || i == rowStart)
        return std::nullopt;
    bool ok = false;
    const int row1 = s.mid(rowStart, i - rowStart).toInt(&ok);
    if (!ok || row1 <= 0 || row1 > 1048576)
        return std::nullopt;
    const int col = lettersToCol(colPart);
    if (col < 0 || col > 16383)
        return std::nullopt;
    return CellAddr{row1 - 1, col};
}

QString errorToString(CellError err) {
    switch (err) {
    case CellError::DivZero: return QStringLiteral("#DIV/0!");
    case CellError::Ref:     return QStringLiteral("#REF!");
    case CellError::Circ:    return QStringLiteral("#CIRC!");
    case CellError::Name:    return QStringLiteral("#NAME?");
    case CellError::Value:   return QStringLiteral("#VALUE!");
    case CellError::NA:      return QStringLiteral("#N/A");
    case CellError::None:    return {};
    }
    return {};
}

QString errorTooltip(CellError err) {
    switch (err) {
    case CellError::DivZero: return trs("err.div0");
    case CellError::Ref:     return trs("err.ref");
    case CellError::Circ:    return trs("err.circ");
    case CellError::Name:    return trs("err.name");
    case CellError::Value:   return trs("err.value");
    case CellError::NA:      return trs("err.na");
    case CellError::None:    return {};
    }
    return {};
}

double dateToExcelSerial(const QDate &d) {
    if (!d.isValid())
        return 0.0;
    return static_cast<double>(excelEpoch().daysTo(d));
}

QDate excelSerialToDate(double serial) {
    return excelEpoch().addDays(static_cast<qint64>(std::floor(serial + 0.5)));
}

static QString addThousands(const QString &intPart, QChar sep) {
    QString out;
    int len = intPart.size();
    int start = (!intPart.isEmpty() && intPart[0] == QLatin1Char('-')) ? 1 : 0;
    if (start)
        out += QLatin1Char('-');
    int digits = len - start;
    for (int i = 0; i < digits; ++i) {
        if (i > 0 && (digits - i) % 3 == 0)
            out += sep;
        out += intPart[start + i];
    }
    return out;
}

QString formatPlainNumber(double v, int decimals) {
    if (std::isnan(v) || std::isinf(v))
        return errorToString(CellError::DivZero);
    if (std::abs(v) < 1e-12)
        v = 0.0;
    const int d = std::clamp(decimals, 0, 10);
    QString s = QString::number(v, 'f', d);
    const int dot = s.indexOf(QLatin1Char('.'));
    if (dot >= 0) {
        return addThousands(s.left(dot), QChar(' ')) + s.mid(dot);
    }
    return addThousands(s, QChar(' '));
}

QString formatCellValue(const CellValue &val, const CellStyle &style) {
    if (std::holds_alternative<std::monostate>(val))
        return {};
    if (const auto *err = std::get_if<CellError>(&val))
        return errorToString(*err);
    if (const auto *b = std::get_if<bool>(&val))
        return *b ? (I18n::instance().isRo() ? QStringLiteral("ADEVĂRAT") : QStringLiteral("TRUE"))
                  : (I18n::instance().isRo() ? QStringLiteral("FALS") : QStringLiteral("FALSE"));
    if (const auto *s = std::get_if<QString>(&val))
        return *s;

    const double num = std::get<double>(val);
    const int d = std::clamp(style.decimals, 0, 10);
    switch (style.numFmt) {
    case NumberFormat::General: {
        if (std::abs(num) < 1e-12)
            return QStringLiteral("0");
        if (std::abs(num) >= 1e12 || (std::abs(num) > 0 && std::abs(num) < 1e-6))
            return QString::number(num, 'g', 8);
        QString s = QString::number(num, 'f', 6);
        while (s.endsWith(QLatin1Char('0')))
            s.chop(1);
        if (s.endsWith(QLatin1Char('.')))
            s.chop(1);
        return s;
    }
    case NumberFormat::Number:
        return formatPlainNumber(num, d);
    case NumberFormat::CurrencyRON:
        return formatPlainNumber(num, d) + QStringLiteral(" RON");
    case NumberFormat::CurrencyEUR:
        return formatPlainNumber(num, d) + QStringLiteral(" €");
    case NumberFormat::CurrencyGBP:
        return QStringLiteral("£") + formatPlainNumber(num, d);
    case NumberFormat::Percent:
        return formatPlainNumber(num * 100.0, d) + QLatin1Char('%');
    case NumberFormat::Date: {
        const QDate dt = excelSerialToDate(num);
        return dt.isValid() ? dt.toString(QStringLiteral("yyyy-MM-dd")) : QString::number(num);
    }
    }
    return QString::number(num);
}

bool tryParseDouble(const QString &text, double &out) {
    QString s = text.trimmed();
    if (s.isEmpty())
        return false;
    bool isPercent = false;
    if (s.endsWith(QLatin1Char('%'))) {
        isPercent = true;
        s.chop(1);
        s = s.trimmed();
    }
    // Strip common currency suffixes/prefixes
    s.remove(QStringLiteral("RON"), Qt::CaseInsensitive);
    s.remove(QStringLiteral("EUR"), Qt::CaseInsensitive);
    s.remove(QStringLiteral("GBP"), Qt::CaseInsensitive);
    s.remove(QStringLiteral("€"));
    s.remove(QStringLiteral("£"));
    s.remove(QStringLiteral("$"));
    s.remove(QLatin1Char(' '));
    s.remove(QChar(0x00A0));
    s = s.trimmed();
    if (s.isEmpty())
        return false;

    // Handle European comma decimal (e.g. 1.234,56 or 12,5)
    const int lastComma = s.lastIndexOf(QLatin1Char(','));
    const int lastDot = s.lastIndexOf(QLatin1Char('.'));
    if (lastComma >= 0 && lastDot >= 0) {
        if (lastComma > lastDot) {
            s.remove(QLatin1Char('.'));
            s.replace(QLatin1Char(','), QLatin1Char('.'));
        } else {
            s.remove(QLatin1Char(','));
        }
    } else if (lastComma >= 0) {
        const int after = s.size() - lastComma - 1;
        if (after == 3 && s.count(QLatin1Char(',')) >= 1) {
            // Could be thousands separator like 1,000; only treat as decimal if single comma and leading 0
            if (s.startsWith(QStringLiteral("0,")) || s.startsWith(QStringLiteral("-0,")))
                s.replace(QLatin1Char(','), QLatin1Char('.'));
            else
                s.replace(QLatin1Char(','), QLatin1Char('.'));
        } else {
            s.replace(QLatin1Char(','), QLatin1Char('.'));
        }
    }

    bool ok = false;
    double val = s.toDouble(&ok);
    if (!ok || std::isnan(val) || std::isinf(val))
        return false;
    if (isPercent)
        val /= 100.0;
    out = val;
    return true;
}

CellValue parseRawLiteral(const QString &raw, bool &isDateOut) {
    isDateOut = false;
    if (raw.isEmpty())
        return std::monostate{};

    const QString trimmed = raw.trimmed();
    if (trimmed.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0 ||
        trimmed.compare(QStringLiteral("ADEVĂRAT"), Qt::CaseInsensitive) == 0)
        return true;
    if (trimmed.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0 ||
        trimmed.compare(QStringLiteral("FALS"), Qt::CaseInsensitive) == 0)
        return false;

    // ISO date YYYY-MM-DD or Romanian DD.MM.YYYY
    static const QRegularExpression isoRe(QStringLiteral(R"(^(\d{4})-(\d{2})-(\d{2})$)"));
    if (auto m = isoRe.match(trimmed); m.hasMatch()) {
        QDate d(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        if (d.isValid()) {
            isDateOut = true;
            return dateToExcelSerial(d);
        }
    }
    static const QRegularExpression roDateRe(QStringLiteral(R"(^(\d{2})\.(\d{2})\.(\d{4})$)"));
    if (auto m = roDateRe.match(trimmed); m.hasMatch()) {
        QDate d(m.captured(3).toInt(), m.captured(2).toInt(), m.captured(1).toInt());
        if (d.isValid()) {
            isDateOut = true;
            return dateToExcelSerial(d);
        }
    }

    // Strict numeric literal parsing (avoid stripping arbitrary text like "TVA 19%")
    if (trimmed.startsWith(QLatin1Char('\'')))
        return raw.mid(1);

    // Pure numeric check (allow optional +/-, digits, . , spaces, trailing %)
    static const QRegularExpression numRe(QStringLiteral(R"(^[+-]?[\d\s.,]+%?\s*$)"));
    if (numRe.match(trimmed).hasMatch()) {
        double v = 0.0;
        if (tryParseDouble(trimmed, v))
            return v;
    }

    return raw;
}

void Sheet::ensureCapacity(int row, int col) {
    if (row >= rowCount)
        rowCount = std::max(row + 200, rowCount + 500);
    if (col >= colCount)
        colCount = std::max(col + 10, colCount + 26);
}

CellData *Sheet::findCell(int row, int col) {
    auto it = cells.find(cellKey(row, col));
    return (it == cells.end()) ? nullptr : &it.value();
}

const CellData *Sheet::findCell(int row, int col) const {
    auto it = cells.constFind(cellKey(row, col));
    return (it == cells.cend()) ? nullptr : &it.value();
}

CellData &Sheet::cellRef(int row, int col) {
    ensureCapacity(row, col);
    return cells[cellKey(row, col)];
}

void Sheet::removeEmptyCell(int row, int col) {
    const quint64 k = cellKey(row, col);
    auto it = cells.find(k);
    if (it != cells.end() && it->isEmpty())
        cells.erase(it);
}

int Sheet::maxUsedRow() const {
    int maxR = -1;
    for (auto it = cells.cbegin(); it != cells.cend(); ++it) {
        if (!it.value().rawInput.isEmpty())
            maxR = std::max(maxR, keyRow(it.key()));
    }
    return maxR;
}

int Sheet::maxUsedCol() const {
    int maxC = -1;
    for (auto it = cells.cbegin(); it != cells.cend(); ++it) {
        if (!it.value().rawInput.isEmpty())
            maxC = std::max(maxC, keyCol(it.key()));
    }
    return maxC;
}

int Sheet::colWidth(int col) const {
    return colWidths.value(col, 118);
}

int Sheet::rowHeight(int row) const {
    return rowHeights.value(row, 26);
}

Workbook::Workbook() {
    resetNew();
}

void Workbook::resetNew(const QString &firstSheetName) {
    m_sheets.clear();
    Sheet s;
    s.name = firstSheetName.isEmpty()
                 ? (trs("sheet.default_prefix") + QStringLiteral("1"))
                 : firstSheetName;
    m_sheets.push_back(std::move(s));
    m_activeSheet = 0;
    m_filePath.clear();
    m_dirty = false;
    clearHistory();
}

void Workbook::setActiveSheetIndex(int idx) {
    if (idx >= 0 && idx < m_sheets.size())
        m_activeSheet = idx;
}

int Workbook::findSheetByName(const QString &name) const {
    for (int i = 0; i < m_sheets.size(); ++i) {
        if (m_sheets[i].name.compare(name, Qt::CaseInsensitive) == 0)
            return i;
    }
    return -1;
}

QString Workbook::uniqueSheetName(const QString &base) const {
    QString candidate = base.trimmed();
    if (candidate.isEmpty())
        candidate = trs("sheet.default_prefix");
    if (findSheetByName(candidate) < 0)
        return candidate;
    for (int i = 2; i < 1000; ++i) {
        QString next = candidate + QString::number(i);
        if (findSheetByName(next) < 0)
            return next;
    }
    return candidate + QStringLiteral("_x");
}

int Workbook::addSheet(const QString &name) {
    pushUndoSnapshot();
    Sheet s;
    if (name.isEmpty()) {
        int n = m_sheets.size() + 1;
        while (findSheetByName(trs("sheet.default_prefix") + QString::number(n)) >= 0)
            ++n;
        s.name = trs("sheet.default_prefix") + QString::number(n);
    } else {
        s.name = uniqueSheetName(name);
    }
    m_sheets.push_back(std::move(s));
    m_activeSheet = m_sheets.size() - 1;
    m_dirty = true;
    return m_activeSheet;
}

bool Workbook::renameSheet(int idx, const QString &newName) {
    if (idx < 0 || idx >= m_sheets.size())
        return false;
    const QString cleaned = newName.trimmed();
    if (cleaned.isEmpty())
        return false;
    const int existing = findSheetByName(cleaned);
    if (existing >= 0 && existing != idx)
        return false;
    pushUndoSnapshot();
    const QString oldName = m_sheets[idx].name;
    m_sheets[idx].name = cleaned;

    // Update cross-sheet references across all sheets
    const QString oldPrefix = oldName.contains(QLatin1Char(' '))
                                  ? (QLatin1Char('\'') + oldName + QStringLiteral("'!"))
                                  : (oldName + QLatin1Char('!'));
    const QString newPrefix = cleaned.contains(QLatin1Char(' '))
                                  ? (QLatin1Char('\'') + cleaned + QStringLiteral("'!"))
                                  : (cleaned + QLatin1Char('!'));
    for (Sheet &sh : m_sheets) {
        for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
            if (it->isFormula() && it->rawInput.contains(oldPrefix, Qt::CaseInsensitive)) {
                it->rawInput.replace(oldPrefix, newPrefix, Qt::CaseInsensitive);
            }
        }
    }
    recalculateAll();
    m_dirty = true;
    return true;
}

int Workbook::duplicateSheet(int idx) {
    if (idx < 0 || idx >= m_sheets.size())
        return -1;
    pushUndoSnapshot();
    Sheet copy = m_sheets[idx];
    copy.name = uniqueSheetName(copy.name + QStringLiteral("_copie"));
    m_sheets.insert(idx + 1, std::move(copy));
    m_activeSheet = idx + 1;
    recalculateAll();
    m_dirty = true;
    return m_activeSheet;
}

bool Workbook::deleteSheet(int idx) {
    if (m_sheets.size() <= 1 || idx < 0 || idx >= m_sheets.size())
        return false;
    pushUndoSnapshot();
    m_sheets.removeAt(idx);
    if (m_activeSheet >= m_sheets.size())
        m_activeSheet = m_sheets.size() - 1;
    recalculateAll();
    m_dirty = true;
    return true;
}

void Workbook::setCellInput(int sheetIdx, int row, int col, const QString &raw, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || row < 0 || col < 0)
        return;
    {
        const Sheet &peekSh = m_sheets.at(sheetIdx);
        const CellData *prev = peekSh.findCell(row, col);
        if (prev && prev->rawInput == raw)
            return;
    }

    if (recordUndo)
        pushUndoSnapshot();

    Sheet &sh = m_sheets[sheetIdx]; // MUST acquire after pushUndoSnapshot() so COW detaches properly
    CellData &cd = sh.cellRef(row, col);
    cd.rawInput = raw;
    if (!cd.isFormula()) {
        bool isDate = false;
        cd.computed = parseRawLiteral(raw, isDate);
        if (isDate && cd.style.numFmt == NumberFormat::General) {
            cd.style.numFmt = NumberFormat::Date;
            cd.hasStyle = true;
        }
        // Auto-detect percent / currency format when user types directly
        if (cd.style.numFmt == NumberFormat::General) {
            const QString t = raw.trimmed();
            if (t.endsWith(QLatin1Char('%')) && std::holds_alternative<double>(cd.computed)) {
                cd.style.numFmt = NumberFormat::Percent;
                cd.style.decimals = 1;
                cd.hasStyle = true;
            }
        }
    }
    sh.removeEmptyCell(row, col);
    recalculateAll();
    m_dirty = true;
}

void Workbook::setCellStyle(int sheetIdx, int row, int col, const CellStyle &style, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || row < 0 || col < 0)
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    CellData &cd = sh.cellRef(row, col);
    cd.style = style;
    cd.hasStyle = !style.isDefault();
    sh.removeEmptyCell(row, col);
    m_dirty = true;
}

void Workbook::applyRangeStyle(int sheetIdx, const CellRange &range,
                               const std::function<void(CellStyle &)> &mutator,
                               bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size())
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    const int r0 = std::max(0, range.top);
    const int c0 = std::max(0, range.left);
    const int r1 = std::min(sh.rowCount - 1, range.bottom);
    const int c1 = std::min(sh.colCount - 1, range.right);
    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) {
            CellData &cd = sh.cellRef(r, c);
            mutator(cd.style);
            cd.hasStyle = !cd.style.isDefault();
            sh.removeEmptyCell(r, c);
        }
    }
    m_dirty = true;
}

void Workbook::clearRange(int sheetIdx, const CellRange &range, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size())
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    for (int r = range.top; r <= range.bottom; ++r) {
        for (int c = range.left; c <= range.right; ++c) {
            if (CellData *cd = sh.findCell(r, c)) {
                cd->rawInput.clear();
                cd->computed = std::monostate{};
                sh.removeEmptyCell(r, c);
            }
        }
    }
    recalculateAll();
    m_dirty = true;
}

void Workbook::insertRow(int sheetIdx, int atRow, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || atRow < 0)
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    QHash<quint64, CellData> next;
    next.reserve(sh.cells.size());
    for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
        int r = keyRow(it.key());
        int c = keyCol(it.key());
        if (r >= atRow)
            ++r;
        CellData cd = std::move(it.value());
        if (cd.isFormula())
            cd.rawInput = shiftFormulaRefs(cd.rawInput, +1, 0, atRow, 0);
        next.insert(cellKey(r, c), std::move(cd));
    }
    sh.cells = std::move(next);
    sh.rowCount += 1;
    recalculateAll();
    m_dirty = true;
}

void Workbook::deleteRow(int sheetIdx, int atRow, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || atRow < 0)
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    QHash<quint64, CellData> next;
    next.reserve(sh.cells.size());
    for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
        int r = keyRow(it.key());
        int c = keyCol(it.key());
        if (r == atRow)
            continue;
        if (r > atRow)
            --r;
        CellData cd = std::move(it.value());
        if (cd.isFormula())
            cd.rawInput = shiftFormulaRefs(cd.rawInput, -1, 0, atRow + 1, 0);
        next.insert(cellKey(r, c), std::move(cd));
    }
    sh.cells = std::move(next);
    if (sh.rowCount > 10)
        sh.rowCount -= 1;
    recalculateAll();
    m_dirty = true;
}

void Workbook::insertColumn(int sheetIdx, int atCol, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || atCol < 0)
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    QHash<quint64, CellData> next;
    next.reserve(sh.cells.size());
    for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
        int r = keyRow(it.key());
        int c = keyCol(it.key());
        if (c >= atCol)
            ++c;
        CellData cd = std::move(it.value());
        if (cd.isFormula())
            cd.rawInput = shiftFormulaRefs(cd.rawInput, 0, +1, 0, atCol);
        next.insert(cellKey(r, c), std::move(cd));
    }
    sh.cells = std::move(next);
    QHash<int, int> nextWidths;
    for (auto it = sh.colWidths.cbegin(); it != sh.colWidths.cend(); ++it) {
        int c = it.key();
        nextWidths.insert(c >= atCol ? c + 1 : c, it.value());
    }
    sh.colWidths = std::move(nextWidths);
    sh.colCount += 1;
    recalculateAll();
    m_dirty = true;
}

void Workbook::deleteColumn(int sheetIdx, int atCol, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size() || atCol < 0)
        return;
    if (recordUndo)
        pushUndoSnapshot();
    Sheet &sh = m_sheets[sheetIdx];
    QHash<quint64, CellData> next;
    next.reserve(sh.cells.size());
    for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
        int r = keyRow(it.key());
        int c = keyCol(it.key());
        if (c == atCol)
            continue;
        if (c > atCol)
            --c;
        CellData cd = std::move(it.value());
        if (cd.isFormula())
            cd.rawInput = shiftFormulaRefs(cd.rawInput, 0, -1, 0, atCol + 1);
        next.insert(cellKey(r, c), std::move(cd));
    }
    sh.cells = std::move(next);
    QHash<int, int> nextWidths;
    for (auto it = sh.colWidths.cbegin(); it != sh.colWidths.cend(); ++it) {
        int c = it.key();
        if (c == atCol)
            continue;
        nextWidths.insert(c > atCol ? c - 1 : c, it.value());
    }
    sh.colWidths = std::move(nextWidths);
    if (sh.colCount > 5)
        sh.colCount -= 1;
    recalculateAll();
    m_dirty = true;
}

void Workbook::sortByColumn(int sheetIdx, int col, bool ascending, int headerRow, bool recordUndo) {
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size())
        return;
    const int maxR = m_sheets.at(sheetIdx).maxUsedRow();
    const int maxC = m_sheets.at(sheetIdx).maxUsedCol();
    const int firstDataRow = headerRow + 1;
    if (maxR < firstDataRow || maxC < 0)
        return;

    if (recordUndo)
        pushUndoSnapshot();

    Sheet &sh = m_sheets[sheetIdx]; // MUST acquire after pushUndoSnapshot() so COW detaches properly

    struct RowPack {
        int origRow = 0;
        QHash<int, CellData> cols;
        CellValue key;
    };

    QVector<RowPack> rows;
    rows.reserve(maxR - firstDataRow + 1);
    for (int r = firstDataRow; r <= maxR; ++r) {
        // Keep trailing summary row containing "TOTAL" pinned if present
        bool hasAny = false;
        RowPack rp;
        rp.origRow = r;
        for (int c = 0; c <= maxC; ++c) {
            if (const CellData *cd = sh.findCell(r, c)) {
                rp.cols.insert(c, *cd);
                if (!cd->rawInput.isEmpty())
                    hasAny = true;
            }
        }
        if (!hasAny)
            continue;
        if (const CellData *kc = sh.findCell(r, col))
            rp.key = kc->computed;
        rows.push_back(std::move(rp));
    }

    auto valueLess = [](const CellValue &a, const CellValue &b) -> bool {
        const double *da = std::get_if<double>(&a);
        const double *db = std::get_if<double>(&b);
        if (da && db)
            return *da < *db;
        if (da && !db)
            return true;
        if (!da && db)
            return false;
        const QString sa = std::holds_alternative<QString>(a) ? std::get<QString>(a) : QString();
        const QString sb = std::holds_alternative<QString>(b) ? std::get<QString>(b) : QString();
        return QString::localeAwareCompare(sa, sb) < 0;
    };

    std::stable_sort(rows.begin(), rows.end(), [&](const RowPack &a, const RowPack &b) {
        const bool aEmpty = std::holds_alternative<std::monostate>(a.key);
        const bool bEmpty = std::holds_alternative<std::monostate>(b.key);
        if (aEmpty != bEmpty)
            return !aEmpty;
        return ascending ? valueLess(a.key, b.key) : valueLess(b.key, a.key);
    });

    // Clear data block
    for (int r = firstDataRow; r <= maxR; ++r) {
        for (int c = 0; c <= maxC; ++c) {
            sh.cells.remove(cellKey(r, c));
        }
    }
    // Re-insert sorted rows
    for (int i = 0; i < rows.size(); ++i) {
        const int dstRow = firstDataRow + i;
        for (auto it = rows[i].cols.cbegin(); it != rows[i].cols.cend(); ++it) {
            sh.cells.insert(cellKey(dstRow, it.key()), it.value());
        }
    }
    recalculateAll();
    m_dirty = true;
}

void Workbook::recalculateAll() {
    FormulaEngine engine(*this);
    engine.recalculateAll();
}

SelectionStats Workbook::computeSelectionStats(int sheetIdx, const QVector<CellRange> &ranges) const {
    SelectionStats st;
    if (sheetIdx < 0 || sheetIdx >= m_sheets.size())
        return st;
    const Sheet &sh = m_sheets[sheetIdx];
    QHash<quint64, bool> visited;
    st.min = std::numeric_limits<double>::infinity();
    st.max = -std::numeric_limits<double>::infinity();

    for (const CellRange &rg : ranges) {
        const qint64 area = qint64(rg.bottom - rg.top + 1) * qint64(rg.right - rg.left + 1);
        // Protect status bar from iterating millions of empty cells on Ctrl+A
        if (area > 50000) {
            for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
                int r = keyRow(it.key());
                int c = keyCol(it.key());
                if (r < rg.top || r > rg.bottom || c < rg.left || c > rg.right)
                    continue;
                if (visited.contains(it.key()))
                    continue;
                visited.insert(it.key(), true);
                const CellData &cd = it.value();
                if (!cd.rawInput.isEmpty()) {
                    ++st.nonEmptyCount;
                    if (const auto *d = std::get_if<double>(&cd.computed)) {
                        ++st.numericCount;
                        st.sum += *d;
                        st.min = std::min(st.min, *d);
                        st.max = std::max(st.max, *d);
                    }
                }
            }
            st.totalCells += static_cast<int>(std::min<qint64>(area, 9999999));
            continue;
        }
        for (int r = rg.top; r <= rg.bottom; ++r) {
            for (int c = rg.left; c <= rg.right; ++c) {
                const quint64 k = cellKey(r, c);
                if (visited.contains(k))
                    continue;
                visited.insert(k, true);
                ++st.totalCells;
                if (const CellData *cd = sh.findCell(r, c)) {
                    if (!cd->rawInput.isEmpty()) {
                        ++st.nonEmptyCount;
                        if (const auto *d = std::get_if<double>(&cd->computed)) {
                            ++st.numericCount;
                            st.sum += *d;
                            st.min = std::min(st.min, *d);
                            st.max = std::max(st.max, *d);
                        }
                    }
                }
            }
        }
    }
    if (st.numericCount > 0) {
        st.avg = st.sum / static_cast<double>(st.numericCount);
    } else {
        st.min = 0.0;
        st.max = 0.0;
    }
    return st;
}

void Workbook::pushUndoSnapshot() {
    m_undoStack.push_back(takeSnapshot());
    if (m_undoStack.size() > kMaxUndo)
        m_undoStack.removeFirst();
    m_redoStack.clear();
}

void Workbook::restoreSnapshot(const Snapshot &s) {
    m_sheets = s.sheets;
    m_activeSheet = std::clamp(s.activeSheet, 0, std::max(0, int(m_sheets.size()) - 1));
    recalculateAll();
    m_dirty = true;
}

bool Workbook::undo() {
    if (m_undoStack.isEmpty())
        return false;
    m_redoStack.push_back(takeSnapshot());
    Snapshot s = m_undoStack.takeLast();
    restoreSnapshot(s);
    return true;
}

bool Workbook::redo() {
    if (m_redoStack.isEmpty())
        return false;
    m_undoStack.push_back(takeSnapshot());
    Snapshot s = m_redoStack.takeLast();
    restoreSnapshot(s);
    return true;
}

void Workbook::clearHistory() {
    m_undoStack.clear();
    m_redoStack.clear();
}

static void styleHeader(Sheet &sh, int row, int c0, int c1, const QColor &bg = QColor("#182233")) {
    for (int c = c0; c <= c1; ++c) {
        CellData &cd = sh.cellRef(row, c);
        cd.style.bold = true;
        cd.style.bgColor = bg;
        cd.style.textColor = QColor("#E6ECF5");
        cd.style.border = true;
        cd.style.hAlign = HAlign::Center;
        cd.hasStyle = true;
    }
}

void Workbook::loadTemplate(TemplateKind kind) {
    m_sheets.clear();
    m_activeSheet = 0;
    m_filePath.clear();
    clearHistory();

    auto setCell = [&](int shIdx, int r, int c, const QString &val,
                       NumberFormat fmt = NumberFormat::General,
                       bool bold = false,
                       const QColor &fg = QColor(),
                       const QColor &bg = QColor(),
                       bool border = true,
                       HAlign align = HAlign::Auto,
                       int dec = 2) {
        CellData &cd = m_sheets[shIdx].cellRef(r, c);
        cd.rawInput = val;
        if (!cd.isFormula()) {
            bool isDate = false;
            cd.computed = parseRawLiteral(val, isDate);
        }
        cd.style.numFmt = fmt;
        cd.style.bold = bold;
        cd.style.textColor = fg;
        cd.style.bgColor = bg;
        cd.style.border = border;
        cd.style.hAlign = align;
        cd.style.decimals = dec;
        cd.hasStyle = !cd.style.isDefault();
    };

    if (kind == TemplateKind::BudgetRON) {
        Sheet s1;
        s1.name = QStringLiteral("Buget");
        s1.colWidths = {{0, 228}, {1, 128}, {2, 128}, {3, 124}, {4, 108}, {5, 120}};
        s1.rowHeights = {{0, 34}, {1, 28}};
        m_sheets.push_back(std::move(s1));

        Sheet s2;
        s2.name = QStringLiteral("Economii");
        s2.colWidths = {{0, 195}, {1, 135}, {2, 135}, {3, 115}};
        m_sheets.push_back(std::move(s2));

        // Sheet 1: Buget Lunar RON
        setCell(0, 0, 0, QStringLiteral("Buget Lunar — Dec 2026"), NumberFormat::General, true, QColor("#60A5FA"), QColor("#111926"), false, HAlign::Left);
        for (int c = 1; c <= 5; ++c)
            setCell(0, 0, c, QString(), NumberFormat::General, false, QColor(), QColor("#111926"), false);

        setCell(0, 1, 0, QStringLiteral("Categorie"));
        setCell(0, 1, 1, QStringLiteral("Planificat"));
        setCell(0, 1, 2, QStringLiteral("Realizat"));
        setCell(0, 1, 3, QStringLiteral("Diferență"));
        setCell(0, 1, 4, QStringLiteral("Pondere %"));
        setCell(0, 1, 5, QStringLiteral("Status"));
        styleHeader(m_sheets[0], 1, 0, 5, QColor("#1B2840"));

        const QVector<std::tuple<QString, double, double>> rows = {
            {QStringLiteral("Chirie / Rată"), 2800, 2800},
            {QStringLiteral("Utilități & Internet"), 680, 745},
            {QStringLiteral("Alimentație"), 2200, 2080},
            {QStringLiteral("Transport & Combustibil"), 850, 790},
            {QStringLiteral("Sănătate"), 450, 320},
            {QStringLiteral("Educație & Cărți"), 500, 480},
            {QStringLiteral("Timp liber"), 700, 820},
            {QStringLiteral("Economii Lunare"), 2000, 2200},
        };
        for (int i = 0; i < rows.size(); ++i) {
            const int r = 2 + i;
            const QColor rowBg = (i % 2 == 0) ? QColor("#0E131B") : QColor("#121822");
            setCell(0, r, 0, std::get<0>(rows[i]), NumberFormat::General, false, QColor("#E6ECF5"), rowBg, true, HAlign::Left);
            setCell(0, r, 1, QString::number(std::get<1>(rows[i])), NumberFormat::CurrencyRON, false, QColor(), rowBg, true, HAlign::Right, 0);
            setCell(0, r, 2, QString::number(std::get<2>(rows[i])), NumberFormat::CurrencyRON, false, QColor(), rowBg, true, HAlign::Right, 0);
            setCell(0, r, 3, QStringLiteral("=B%1-C%1").arg(r + 1), NumberFormat::CurrencyRON, false, QColor(), rowBg, true, HAlign::Right, 0);
            setCell(0, r, 4, QStringLiteral("=C%1/$C$11").arg(r + 1), NumberFormat::Percent, false, QColor("#8B97A8"), rowBg, true, HAlign::Right, 1);
            setCell(0, r, 5, QStringLiteral("=IF(C%1<=B%1,\"În buget\",\"Depășire\")").arg(r + 1), NumberFormat::General, false, QColor("#22C55E"), rowBg, true, HAlign::Center);
        }

        // Totals row (row 10 -> Excel row 11)
        setCell(0, 10, 0, QStringLiteral("TOTAL CHELTUIELI"), NumberFormat::General, true, QColor("#E6ECF5"), QColor("#162133"), true, HAlign::Left);
        setCell(0, 10, 1, QStringLiteral("=SUM(B3:B10)"), NumberFormat::CurrencyRON, true, QColor("#60A5FA"), QColor("#162133"), true, HAlign::Right, 0);
        setCell(0, 10, 2, QStringLiteral("=SUM(C3:C10)"), NumberFormat::CurrencyRON, true, QColor("#60A5FA"), QColor("#162133"), true, HAlign::Right, 0);
        setCell(0, 10, 3, QStringLiteral("=SUM(D3:D10)"), NumberFormat::CurrencyRON, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Right, 0);
        setCell(0, 10, 4, QStringLiteral("=SUM(E3:E10)"), NumberFormat::Percent, true, QColor("#E6ECF5"), QColor("#162133"), true, HAlign::Right, 1);
        setCell(0, 10, 5, QStringLiteral("=IF(D11>=0,\"OK\",\"Atenție\")"), NumberFormat::General, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Center);

        // Summary block referencing Sheet 2 (cross-sheet formula!)
        setCell(0, 12, 0, QStringLiteral("Venit Lunar Total"), NumberFormat::General, true, QColor("#E6ECF5"), QColor("#131C2A"), true, HAlign::Left);
        setCell(0, 12, 1, QStringLiteral("12500"), NumberFormat::CurrencyRON, true, QColor("#22C55E"), QColor("#131C2A"), true, HAlign::Right, 0);
        setCell(0, 13, 0, QStringLiteral("Sold Disponibil"), NumberFormat::General, true, QColor("#E6ECF5"), QColor("#131C2A"), true, HAlign::Left);
        setCell(0, 13, 1, QStringLiteral("=B13-C11"), NumberFormat::CurrencyRON, true, QColor("#60A5FA"), QColor("#131C2A"), true, HAlign::Right, 0);
        setCell(0, 14, 0, QStringLiteral("Fond Economii (Foaia 2)"), NumberFormat::General, true, QColor("#E6ECF5"), QColor("#131C2A"), true, HAlign::Left);
        setCell(0, 14, 1, QStringLiteral("=Economii!C6"), NumberFormat::CurrencyRON, true, QColor("#F59E0B"), QColor("#131C2A"), true, HAlign::Right, 0);

        // Sheet 2: Economii
        setCell(1, 0, 0, QStringLiteral("Fond de Economii & Obiective"), NumberFormat::General, true, QColor("#60A5FA"), QColor("#111926"), false, HAlign::Left);
        setCell(1, 1, 0, QStringLiteral("Obiectiv"));
        setCell(1, 1, 1, QStringLiteral("Țintă"));
        setCell(1, 1, 2, QStringLiteral("Acumulat"));
        setCell(1, 1, 3, QStringLiteral("Progres %"));
        styleHeader(m_sheets[1], 1, 0, 3, QColor("#1B2840"));

        setCell(1, 2, 0, QStringLiteral("Fond de urgență"), NumberFormat::General, false, QColor(), QColor("#0E131B"));
        setCell(1, 2, 1, QStringLiteral("30000"), NumberFormat::CurrencyRON, false, QColor(), QColor("#0E131B"), true, HAlign::Right, 0);
        setCell(1, 2, 2, QStringLiteral("24500"), NumberFormat::CurrencyRON, false, QColor(), QColor("#0E131B"), true, HAlign::Right, 0);
        setCell(1, 2, 3, QStringLiteral("=C3/B3"), NumberFormat::Percent, false, QColor("#22C55E"), QColor("#0E131B"), true, HAlign::Right, 1);

        setCell(1, 3, 0, QStringLiteral("Vacanță 2027"), NumberFormat::General, false, QColor(), QColor("#121822"));
        setCell(1, 3, 1, QStringLiteral("12000"), NumberFormat::CurrencyRON, false, QColor(), QColor("#121822"), true, HAlign::Right, 0);
        setCell(1, 3, 2, QStringLiteral("7200"), NumberFormat::CurrencyRON, false, QColor(), QColor("#121822"), true, HAlign::Right, 0);
        setCell(1, 3, 3, QStringLiteral("=C4/B4"), NumberFormat::Percent, false, QColor("#F59E0B"), QColor("#121822"), true, HAlign::Right, 1);

        setCell(1, 4, 0, QStringLiteral("Upgrade Workstation"), NumberFormat::General, false, QColor(), QColor("#0E131B"));
        setCell(1, 4, 1, QStringLiteral("18000"), NumberFormat::CurrencyRON, false, QColor(), QColor("#0E131B"), true, HAlign::Right, 0);
        setCell(1, 4, 2, QStringLiteral("11800"), NumberFormat::CurrencyRON, false, QColor(), QColor("#0E131B"), true, HAlign::Right, 0);
        setCell(1, 4, 3, QStringLiteral("=C5/B5"), NumberFormat::Percent, false, QColor("#60A5FA"), QColor("#0E131B"), true, HAlign::Right, 1);

        setCell(1, 5, 0, QStringLiteral("TOTAL"), NumberFormat::General, true, QColor(), QColor("#162133"));
        setCell(1, 5, 1, QStringLiteral("=SUM(B3:B5)"), NumberFormat::CurrencyRON, true, QColor("#60A5FA"), QColor("#162133"), true, HAlign::Right, 0);
        setCell(1, 5, 2, QStringLiteral("=SUM(C3:C5)"), NumberFormat::CurrencyRON, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Right, 0);
        setCell(1, 5, 3, QStringLiteral("=C6/B6"), NumberFormat::Percent, true, QColor("#E6ECF5"), QColor("#162133"), true, HAlign::Right, 1);
    } else if (kind == TemplateKind::InvoiceRO) {
        Sheet s;
        s.name = QStringLiteral("Factură");
        s.colWidths = {{0, 230}, {1, 80}, {2, 125}, {3, 125}, {4, 125}};
        m_sheets.push_back(std::move(s));

        setCell(0, 0, 0, QStringLiteral("FACTURĂ FISCALĂ — SERIA OMG NR. 2026-042"), NumberFormat::General, true, QColor("#60A5FA"), QColor("#111926"), false, HAlign::Left);
        setCell(0, 1, 0, QStringLiteral("Data emiterii: 2026-12-26"), NumberFormat::General, false, QColor("#8B97A8"), QColor(), false);
        setCell(0, 1, 3, QStringLiteral("Client:"), NumberFormat::General, true, QColor("#8B97A8"), QColor(), false, HAlign::Right);
        setCell(0, 1, 4, QStringLiteral("SC Exemplu SRL"), NumberFormat::General, true, QColor("#E6ECF5"), QColor(), false);

        setCell(0, 3, 0, QStringLiteral("Produs / Serviciu"));
        setCell(0, 3, 1, QStringLiteral("Cant."));
        setCell(0, 3, 2, QStringLiteral("Preț unitar"));
        setCell(0, 3, 3, QStringLiteral("Valoare fără TVA"));
        setCell(0, 3, 4, QStringLiteral("TVA 19%"));
        styleHeader(m_sheets[0], 3, 0, 4, QColor("#1B2840"));

        setCell(0, 4, 0, QStringLiteral("Dezvoltare aplicație nativă Qt6"));
        setCell(0, 4, 1, QStringLiteral("12"), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 0);
        setCell(0, 4, 2, QStringLiteral("450"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 4, 3, QStringLiteral("=B5*C5"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 4, 4, QStringLiteral("=D5*0.19"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);

        setCell(0, 5, 0, QStringLiteral("Audit performanță & optimizare"));
        setCell(0, 5, 1, QStringLiteral("6"), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 0);
        setCell(0, 5, 2, QStringLiteral("380"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 5, 3, QStringLiteral("=B6*C6"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 5, 4, QStringLiteral("=D6*0.19"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);

        setCell(0, 6, 0, QStringLiteral("Mentenanță server Linux"));
        setCell(0, 6, 1, QStringLiteral("1"), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 0);
        setCell(0, 6, 2, QStringLiteral("1200"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 6, 3, QStringLiteral("=B7*C7"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);
        setCell(0, 6, 4, QStringLiteral("=D7*0.19"), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 2);

        setCell(0, 8, 2, QStringLiteral("Subtotal:"), NumberFormat::General, true, QColor("#8B97A8"), QColor("#161C26"), true, HAlign::Right);
        setCell(0, 8, 3, QStringLiteral("=SUM(D5:D7)"), NumberFormat::CurrencyRON, true, QColor("#E6ECF5"), QColor("#161C26"), true, HAlign::Right, 2);
        setCell(0, 8, 4, QStringLiteral("=SUM(E5:E7)"), NumberFormat::CurrencyRON, true, QColor("#E6ECF5"), QColor("#161C26"), true, HAlign::Right, 2);

        setCell(0, 9, 2, QStringLiteral("TOTAL DE PLATĂ:"), NumberFormat::General, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Right);
        setCell(0, 9, 3, QStringLiteral("=D9+E9"), NumberFormat::CurrencyRON, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Right, 2);
    } else if (kind == TemplateKind::Inventory) {
        Sheet s;
        s.name = QStringLiteral("Inventar");
        s.colWidths = {{0, 95}, {1, 210}, {2, 85}, {3, 125}, {4, 130}, {5, 135}};
        m_sheets.push_back(std::move(s));

        setCell(0, 0, 0, QStringLiteral("SKU"));
        setCell(0, 0, 1, QStringLiteral("Produs"));
        setCell(0, 0, 2, QStringLiteral("Stoc"));
        setCell(0, 0, 3, QStringLiteral("Preț unitar"));
        setCell(0, 0, 4, QStringLiteral("Valoare stoc"));
        setCell(0, 0, 5, QStringLiteral("Status"));
        styleHeader(m_sheets[0], 0, 0, 5, QColor("#1B2840"));

        const QVector<std::tuple<QString, QString, int, double>> items = {
            {QStringLiteral("PRD-01"), QStringLiteral("Laptop ThinkPad Z16"), 14, 7850},
            {QStringLiteral("PRD-02"), QStringLiteral("Monitor 4K OLED 27\""), 6, 3290},
            {QStringLiteral("PRD-03"), QStringLiteral("SSD NVMe 4TB Gen4"), 3, 1450},
            {QStringLiteral("PRD-04"), QStringLiteral("Dock Thunderbolt 4"), 22, 1180},
            {QStringLiteral("PRD-05"), QStringLiteral("Tastatură mecanică"), 4, 620},
            {QStringLiteral("PRD-06"), QStringLiteral("Mouse ergonomic Pro"), 19, 440},
        };
        for (int i = 0; i < items.size(); ++i) {
            const int r = 1 + i;
            setCell(0, r, 0, std::get<0>(items[i]), NumberFormat::General, false, QColor("#8B97A8"), QColor(), true, HAlign::Center);
            setCell(0, r, 1, std::get<1>(items[i]));
            setCell(0, r, 2, QString::number(std::get<2>(items[i])), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 0);
            setCell(0, r, 3, QString::number(std::get<3>(items[i])), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 0);
            setCell(0, r, 4, QStringLiteral("=C%1*D%1").arg(r + 1), NumberFormat::CurrencyRON, false, QColor(), QColor(), true, HAlign::Right, 0);
            setCell(0, r, 5, QStringLiteral("=IF(C%1<5,\"Comandă urgent\",\"Stoc OK\")").arg(r + 1), NumberFormat::General, false, QColor("#F59E0B"), QColor(), true, HAlign::Center);
        }
        setCell(0, 7, 1, QStringLiteral("TOTAL INVENTAR"), NumberFormat::General, true, QColor("#E6ECF5"), QColor("#162133"));
        setCell(0, 7, 2, QStringLiteral("=SUM(C2:C7)"), NumberFormat::Number, true, QColor("#60A5FA"), QColor("#162133"), true, HAlign::Center, 0);
        setCell(0, 7, 4, QStringLiteral("=SUM(E2:E7)"), NumberFormat::CurrencyRON, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Right, 0);
    } else if (kind == TemplateKind::Grades) {
        Sheet s;
        s.name = QStringLiteral("Catalog");
        s.colWidths = {{0, 175}, {1, 100}, {2, 100}, {3, 100}, {4, 100}, {5, 115}};
        m_sheets.push_back(std::move(s));

        setCell(0, 0, 0, QStringLiteral("Elev / Student"));
        setCell(0, 0, 1, QStringLiteral("Matematică"));
        setCell(0, 0, 2, QStringLiteral("Informatică"));
        setCell(0, 0, 3, QStringLiteral("Fizică"));
        setCell(0, 0, 4, QStringLiteral("Media"));
        setCell(0, 0, 5, QStringLiteral("Rezultat"));
        styleHeader(m_sheets[0], 0, 0, 5, QColor("#1B2840"));

        const QVector<std::tuple<QString, double, double, double>> students = {
            {QStringLiteral("Popescu Andrei"), 9.5, 10, 9.0},
            {QStringLiteral("Ionescu Maria"), 8.5, 9.5, 9.0},
            {QStringLiteral("Dumitrescu Vlad"), 7.0, 8.0, 6.5},
            {QStringLiteral("Stan Elena"), 10, 9.5, 9.5},
            {QStringLiteral("Georgescu Radu"), 4.5, 5.0, 4.0},
            {QStringLiteral("Marinescu Ioana"), 8.0, 8.5, 7.5},
        };
        for (int i = 0; i < students.size(); ++i) {
            const int r = 1 + i;
            setCell(0, r, 0, std::get<0>(students[i]));
            setCell(0, r, 1, QString::number(std::get<1>(students[i])), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 2);
            setCell(0, r, 2, QString::number(std::get<2>(students[i])), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 2);
            setCell(0, r, 3, QString::number(std::get<3>(students[i])), NumberFormat::Number, false, QColor(), QColor(), true, HAlign::Center, 2);
            setCell(0, r, 4, QStringLiteral("=ROUND(AVERAGE(B%1:D%1),2)").arg(r + 1), NumberFormat::Number, true, QColor("#60A5FA"), QColor(), true, HAlign::Center, 2);
            setCell(0, r, 5, QStringLiteral("=IF(E%1>=5,\"Promovat\",\"Respins\")").arg(r + 1), NumberFormat::General, false, QColor("#22C55E"), QColor(), true, HAlign::Center);
        }
        setCell(0, 8, 0, QStringLiteral("Media clasei"), NumberFormat::General, true, QColor(), QColor("#162133"));
        setCell(0, 8, 4, QStringLiteral("=ROUND(AVERAGE(E2:E7),2)"), NumberFormat::Number, true, QColor("#22C55E"), QColor("#162133"), true, HAlign::Center, 2);
        setCell(0, 9, 0, QStringLiteral("Nota maximă"), NumberFormat::General, true, QColor(), QColor("#162133"));
        setCell(0, 9, 4, QStringLiteral("=MAX(E2:E7)"), NumberFormat::Number, true, QColor("#60A5FA"), QColor("#162133"), true, HAlign::Center, 2);
        setCell(0, 10, 0, QStringLiteral("Total elevi"), NumberFormat::General, true, QColor(), QColor("#162133"));
        setCell(0, 10, 4, QStringLiteral("=COUNTA(A2:A7)"), NumberFormat::Number, true, QColor("#E6ECF5"), QColor("#162133"), true, HAlign::Center, 0);
    }

    recalculateAll();
    m_dirty = false;
}

} // namespace omagrid
