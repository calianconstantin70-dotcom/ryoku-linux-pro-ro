#include "formula_engine.hpp"

#include <QDate>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <functional>

namespace omagrid {

namespace {

enum class TokKind {
    End,
    Number,
    String,
    Ident,
    QuotedSheet,
    Plus,
    Minus,
    Star,
    Slash,
    Caret,
    Amp,
    LParen,
    RParen,
    Comma,
    Semicolon,
    Colon,
    Bang,
    Eq,
    Neq,
    Lt,
    Le,
    Gt,
    Ge,
    Invalid
};

struct Token {
    TokKind kind = TokKind::End;
    QString text;
    double number = 0.0;
};

QVector<Token> tokenize(const QString &src) {
    QVector<Token> toks;
    int i = 0;
    const int n = src.size();
    while (i < n) {
        const QChar c = src[i];
        if (c.isSpace()) {
            ++i;
            continue;
        }
        if (c == QLatin1Char('"')) {
            ++i;
            QString s;
            while (i < n) {
                if (src[i] == QLatin1Char('"')) {
                    if (i + 1 < n && src[i + 1] == QLatin1Char('"')) {
                        s += QLatin1Char('"');
                        i += 2;
                    } else {
                        ++i;
                        break;
                    }
                } else {
                    s += src[i++];
                }
            }
            toks.push_back({TokKind::String, s, 0.0});
            continue;
        }
        if (c == QLatin1Char('\'')) {
            ++i;
            QString s;
            while (i < n) {
                if (src[i] == QLatin1Char('\'')) {
                    if (i + 1 < n && src[i + 1] == QLatin1Char('\'')) {
                        s += QLatin1Char('\'');
                        i += 2;
                    } else {
                        ++i;
                        break;
                    }
                } else {
                    s += src[i++];
                }
            }
            toks.push_back({TokKind::QuotedSheet, s, 0.0});
            continue;
        }
        if (c.isDigit() || (c == QLatin1Char('.') && i + 1 < n && src[i + 1].isDigit())) {
            int start = i;
            while (i < n && (src[i].isDigit() || src[i] == QLatin1Char('.')))
                ++i;
            if (i < n && (src[i] == QLatin1Char('e') || src[i] == QLatin1Char('E'))) {
                ++i;
                if (i < n && (src[i] == QLatin1Char('+') || src[i] == QLatin1Char('-')))
                    ++i;
                while (i < n && src[i].isDigit())
                    ++i;
            }
            const QString numStr = src.mid(start, i - start);
            bool ok = false;
            const double val = numStr.toDouble(&ok);
            toks.push_back({ok ? TokKind::Number : TokKind::Invalid, numStr, val});
            continue;
        }
        if (c.isLetter() || c == QLatin1Char('_') || c == QLatin1Char('$')) {
            int start = i;
            while (i < n && (src[i].isLetterOrNumber() || src[i] == QLatin1Char('_') ||
                             src[i] == QLatin1Char('$') || src[i] == QLatin1Char('.')))
                ++i;
            toks.push_back({TokKind::Ident, src.mid(start, i - start), 0.0});
            continue;
        }
        switch (c.unicode()) {
        case '+': toks.push_back({TokKind::Plus, QStringLiteral("+"), 0}); ++i; break;
        case '-': toks.push_back({TokKind::Minus, QStringLiteral("-"), 0}); ++i; break;
        case '*': toks.push_back({TokKind::Star, QStringLiteral("*"), 0}); ++i; break;
        case '/': toks.push_back({TokKind::Slash, QStringLiteral("/"), 0}); ++i; break;
        case '^': toks.push_back({TokKind::Caret, QStringLiteral("^"), 0}); ++i; break;
        case '&': toks.push_back({TokKind::Amp, QStringLiteral("&"), 0}); ++i; break;
        case '(': toks.push_back({TokKind::LParen, QStringLiteral("("), 0}); ++i; break;
        case ')': toks.push_back({TokKind::RParen, QStringLiteral(")"), 0}); ++i; break;
        case ',': toks.push_back({TokKind::Comma, QStringLiteral(","), 0}); ++i; break;
        case ';': toks.push_back({TokKind::Semicolon, QStringLiteral(";"), 0}); ++i; break;
        case ':': toks.push_back({TokKind::Colon, QStringLiteral(":"), 0}); ++i; break;
        case '!':
            if (i + 1 < n && src[i + 1] == QLatin1Char('=')) {
                toks.push_back({TokKind::Neq, QStringLiteral("!="), 0});
                i += 2;
            } else {
                toks.push_back({TokKind::Bang, QStringLiteral("!"), 0});
                ++i;
            }
            break;
        case '=': toks.push_back({TokKind::Eq, QStringLiteral("="), 0}); ++i; break;
        case '<':
            if (i + 1 < n && src[i + 1] == QLatin1Char('>')) {
                toks.push_back({TokKind::Neq, QStringLiteral("<>"), 0});
                i += 2;
            } else if (i + 1 < n && src[i + 1] == QLatin1Char('=')) {
                toks.push_back({TokKind::Le, QStringLiteral("<="), 0});
                i += 2;
            } else {
                toks.push_back({TokKind::Lt, QStringLiteral("<"), 0});
                ++i;
            }
            break;
        case '>':
            if (i + 1 < n && src[i + 1] == QLatin1Char('=')) {
                toks.push_back({TokKind::Ge, QStringLiteral(">="), 0});
                i += 2;
            } else {
                toks.push_back({TokKind::Gt, QStringLiteral(">"), 0});
                ++i;
            }
            break;
        default:
            toks.push_back({TokKind::Invalid, QString(c), 0});
            ++i;
            break;
        }
    }
    toks.push_back({TokKind::End, {}, 0});
    return toks;
}

bool toNumber(const CellValue &v, double &out, CellError &errOut) {
    errOut = CellError::None;
    if (const auto *e = std::get_if<CellError>(&v)) {
        errOut = *e;
        return false;
    }
    if (std::holds_alternative<std::monostate>(v)) {
        out = 0.0;
        return true;
    }
    if (const auto *d = std::get_if<double>(&v)) {
        out = *d;
        return true;
    }
    if (const auto *b = std::get_if<bool>(&v)) {
        out = *b ? 1.0 : 0.0;
        return true;
    }
    if (const auto *s = std::get_if<QString>(&v)) {
        if (s->trimmed().isEmpty()) {
            out = 0.0;
            return true;
        }
        if (tryParseDouble(*s, out))
            return true;
        errOut = CellError::Value;
        return false;
    }
    errOut = CellError::Value;
    return false;
}

bool toBool(const CellValue &v, bool &out, CellError &errOut) {
    errOut = CellError::None;
    if (const auto *e = std::get_if<CellError>(&v)) {
        errOut = *e;
        return false;
    }
    if (std::holds_alternative<std::monostate>(v)) {
        out = false;
        return true;
    }
    if (const auto *b = std::get_if<bool>(&v)) {
        out = *b;
        return true;
    }
    if (const auto *d = std::get_if<double>(&v)) {
        out = (std::abs(*d) > 1e-12);
        return true;
    }
    if (const auto *s = std::get_if<QString>(&v)) {
        if (s->compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0 ||
            s->compare(QStringLiteral("ADEVĂRAT"), Qt::CaseInsensitive) == 0) {
            out = true;
            return true;
        }
        if (s->compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0 ||
            s->compare(QStringLiteral("FALS"), Qt::CaseInsensitive) == 0 ||
            s->isEmpty()) {
            out = false;
            return true;
        }
    }
    errOut = CellError::Value;
    return false;
}

QString toString(const CellValue &v) {
    if (std::holds_alternative<std::monostate>(v))
        return {};
    if (const auto *e = std::get_if<CellError>(&v))
        return errorToString(*e);
    if (const auto *b = std::get_if<bool>(&v))
        return *b ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    if (const auto *s = std::get_if<QString>(&v))
        return *s;
    const double d = std::get<double>(v);
    if (std::abs(d - std::round(d)) < 1e-11 && std::abs(d) < 1e12)
        return QString::number(static_cast<qint64>(std::round(d)));
    QString s = QString::number(d, 'g', 10);
    return s;
}

int compareValues(const CellValue &a, const CellValue &b) {
    const auto *da = std::get_if<double>(&a);
    const auto *db = std::get_if<double>(&b);
    if (da && db) {
        if (std::abs(*da - *db) < 1e-11)
            return 0;
        return (*da < *db) ? -1 : 1;
    }
    if (std::holds_alternative<std::monostate>(a) && db) {
        if (std::abs(*db) < 1e-11)
            return 0;
        return (0.0 < *db) ? -1 : 1;
    }
    if (da && std::holds_alternative<std::monostate>(b)) {
        if (std::abs(*da) < 1e-11)
            return 0;
        return (*da < 0.0) ? -1 : 1;
    }
    const auto *ba = std::get_if<bool>(&a);
    const auto *bb = std::get_if<bool>(&b);
    if (ba && bb)
        return (*ba == *bb) ? 0 : (*ba ? 1 : -1);
    const QString sa = toString(a);
    const QString sb = toString(b);
    const int cmp = sa.compare(sb, Qt::CaseInsensitive);
    return (cmp == 0) ? 0 : (cmp < 0 ? -1 : 1);
}

struct ArgItem {
    bool isRange = false;
    int sheetIdx = 0;
    CellRange range;
    CellValue value;
};

class Parser {
public:
    Parser(const QVector<Token> &toks, Workbook &wb, int curSheet,
           std::function<CellValue(int, int, int)> resolveCell)
        : m_toks(toks), m_wb(wb), m_curSheet(curSheet), m_resolveCell(std::move(resolveCell)) {}

    CellValue parse() {
        CellValue v = parseComparison();
        if (peek().kind != TokKind::End) {
            if (!std::holds_alternative<CellError>(v))
                return CellError::Value;
        }
        return v;
    }

private:
    const Token &peek(int offset = 0) const {
        const int idx = m_pos + offset;
        if (idx >= m_toks.size())
            return m_toks.back();
        return m_toks[idx];
    }

    const Token &consume() {
        const Token &t = peek();
        if (m_pos < m_toks.size() - 1)
            ++m_pos;
        return t;
    }

    CellValue parseComparison() {
        CellValue lhs = parseConcat();
        while (true) {
            const TokKind k = peek().kind;
            if (k != TokKind::Eq && k != TokKind::Neq && k != TokKind::Lt &&
                k != TokKind::Le && k != TokKind::Gt && k != TokKind::Ge)
                break;
            consume();
            CellValue rhs = parseConcat();
            if (std::holds_alternative<CellError>(lhs))
                return lhs;
            if (std::holds_alternative<CellError>(rhs))
                return rhs;
            const int cmp = compareValues(lhs, rhs);
            switch (k) {
            case TokKind::Eq:  lhs = (cmp == 0); break;
            case TokKind::Neq: lhs = (cmp != 0); break;
            case TokKind::Lt:  lhs = (cmp < 0); break;
            case TokKind::Le:  lhs = (cmp <= 0); break;
            case TokKind::Gt:  lhs = (cmp > 0); break;
            case TokKind::Ge:  lhs = (cmp >= 0); break;
            default: break;
            }
        }
        return lhs;
    }

    CellValue parseConcat() {
        CellValue lhs = parseAddSub();
        while (peek().kind == TokKind::Amp) {
            consume();
            CellValue rhs = parseAddSub();
            if (std::holds_alternative<CellError>(lhs))
                return lhs;
            if (std::holds_alternative<CellError>(rhs))
                return rhs;
            lhs = toString(lhs) + toString(rhs);
        }
        return lhs;
    }

    CellValue parseAddSub() {
        CellValue lhs = parseMulDiv();
        while (peek().kind == TokKind::Plus || peek().kind == TokKind::Minus) {
            const TokKind k = consume().kind;
            CellValue rhs = parseMulDiv();
            double a = 0, b = 0;
            CellError err = CellError::None;
            if (!toNumber(lhs, a, err))
                return err;
            if (!toNumber(rhs, b, err))
                return err;
            lhs = (k == TokKind::Plus) ? (a + b) : (a - b);
        }
        return lhs;
    }

    CellValue parseMulDiv() {
        CellValue lhs = parsePower();
        while (peek().kind == TokKind::Star || peek().kind == TokKind::Slash) {
            const TokKind k = consume().kind;
            CellValue rhs = parsePower();
            double a = 0, b = 0;
            CellError err = CellError::None;
            if (!toNumber(lhs, a, err))
                return err;
            if (!toNumber(rhs, b, err))
                return err;
            if (k == TokKind::Slash) {
                if (std::abs(b) < 1e-15)
                    return CellError::DivZero;
                lhs = a / b;
            } else {
                lhs = a * b;
            }
        }
        return lhs;
    }

    CellValue parsePower() {
        CellValue base = parseUnary();
        if (peek().kind == TokKind::Caret) {
            consume();
            CellValue exp = parsePower(); // Right-associative
            double a = 0, b = 0;
            CellError err = CellError::None;
            if (!toNumber(base, a, err))
                return err;
            if (!toNumber(exp, b, err))
                return err;
            const double res = std::pow(a, b);
            if (std::isnan(res) || std::isinf(res))
                return CellError::Value;
            return res;
        }
        return base;
    }

    CellValue parseUnary() {
        if (peek().kind == TokKind::Minus) {
            consume();
            CellValue v = parseUnary();
            double d = 0;
            CellError err = CellError::None;
            if (!toNumber(v, d, err))
                return err;
            return -d;
        }
        if (peek().kind == TokKind::Plus) {
            consume();
            CellValue v = parseUnary();
            double d = 0;
            CellError err = CellError::None;
            if (!toNumber(v, d, err))
                return err;
            return d;
        }
        return parsePrimary();
    }

    bool parseSheetAndCell(int &sheetIdx, CellAddr &addr) {
        const int savePos = m_pos;
        sheetIdx = m_curSheet;
        if ((peek().kind == TokKind::QuotedSheet || peek().kind == TokKind::Ident) &&
            peek(1).kind == TokKind::Bang) {
            const QString sname = consume().text;
            consume(); // '!'
            sheetIdx = m_wb.findSheetByName(sname);
            if (sheetIdx < 0) {
                m_pos = savePos;
                return false;
            }
        }
        if (peek().kind == TokKind::Ident) {
            const auto parsed = parseAddress(peek().text);
            if (parsed.has_value()) {
                addr = *parsed;
                consume();
                return true;
            }
        }
        m_pos = savePos;
        return false;
    }

    ArgItem parseArg() {
        const int savePos = m_pos;
        int shIdx = m_curSheet;
        CellAddr a1;
        if (parseSheetAndCell(shIdx, a1)) {
            if (peek().kind == TokKind::Colon) {
                consume();
                int shIdx2 = shIdx;
                CellAddr a2;
                if (peek().kind == TokKind::Ident) {
                    const auto p2 = parseAddress(peek().text);
                    if (p2.has_value()) {
                        consume();
                        a2 = *p2;
                        CellRange rg{
                            std::min(a1.row, a2.row),
                            std::min(a1.col, a2.col),
                            std::max(a1.row, a2.row),
                            std::max(a1.col, a2.col)
                        };
                        ArgItem it;
                        it.isRange = true;
                        it.sheetIdx = shIdx;
                        it.range = rg;
                        return it;
                    }
                }
                if (parseSheetAndCell(shIdx2, a2)) {
                    CellRange rg{
                        std::min(a1.row, a2.row),
                        std::min(a1.col, a2.col),
                        std::max(a1.row, a2.row),
                        std::max(a1.col, a2.col)
                    };
                    ArgItem it;
                    it.isRange = true;
                    it.sheetIdx = shIdx;
                    it.range = rg;
                    return it;
                }
                ArgItem bad;
                bad.value = CellError::Ref;
                return bad;
            }
            // Standalone cell reference ONLY if followed by arg delimiter
            const TokKind nextK = peek().kind;
            if (nextK == TokKind::Comma || nextK == TokKind::Semicolon || nextK == TokKind::RParen || nextK == TokKind::End) {
                ArgItem it;
                it.isRange = false;
                it.sheetIdx = shIdx;
                it.value = m_resolveCell(shIdx, a1.row, a1.col);
                return it;
            }
            // Otherwise backtrack and parse full expression (e.g. B1>50, A1+B1)
            m_pos = savePos;
            ArgItem it;
            it.value = parseComparison();
            return it;
        }
        m_pos = savePos;
        ArgItem it;
        it.value = parseComparison();
        return it;
    }

    CellValue parsePrimary() {
        const Token &t = peek();
        if (t.kind == TokKind::Number) {
            consume();
            return t.number;
        }
        if (t.kind == TokKind::String) {
            consume();
            return t.text;
        }
        if (t.kind == TokKind::LParen) {
            consume();
            CellValue v = parseComparison();
            if (peek().kind != TokKind::RParen)
                return CellError::Value;
            consume();
            return v;
        }

        // Cross-sheet reference error detection if sheet doesn't exist
        if ((t.kind == TokKind::QuotedSheet || t.kind == TokKind::Ident) &&
            peek(1).kind == TokKind::Bang) {
            int sh = m_wb.findSheetByName(t.text);
            consume();
            consume();
            if (sh < 0)
                return CellError::Ref;
            if (peek().kind == TokKind::Ident) {
                auto a = parseAddress(peek().text);
                if (a.has_value()) {
                    consume();
                    return m_resolveCell(sh, a->row, a->col);
                }
            }
            return CellError::Ref;
        }

        if (t.kind == TokKind::Ident) {
            // Function call?
            if (peek(1).kind == TokKind::LParen) {
                const QString fname = consume().text.toUpper();
                consume(); // '('
                QVector<ArgItem> args;
                if (peek().kind != TokKind::RParen) {
                    while (true) {
                        args.push_back(parseArg());
                        if (peek().kind == TokKind::Comma || peek().kind == TokKind::Semicolon) {
                            consume();
                            continue;
                        }
                        break;
                    }
                }
                if (peek().kind != TokKind::RParen)
                    return CellError::Value;
                consume();
                return evalFunction(fname, args);
            }

            // Boolean literals
            if (t.text.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0 ||
                t.text.compare(QStringLiteral("ADEVĂRAT"), Qt::CaseInsensitive) == 0) {
                consume();
                return true;
            }
            if (t.text.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0 ||
                t.text.compare(QStringLiteral("FALS"), Qt::CaseInsensitive) == 0) {
                consume();
                return false;
            }

            // Error literals
            if (t.text.startsWith(QLatin1Char('#'))) {
                consume();
                return CellError::Ref;
            }

            // Cell address
            const auto addr = parseAddress(t.text);
            if (addr.has_value()) {
                consume();
                return m_resolveCell(m_curSheet, addr->row, addr->col);
            }

            consume();
            return CellError::Name;
        }

        consume();
        return CellError::Value;
    }

    CellError collectNumbers(const QVector<ArgItem> &args, QVector<double> &nums, bool strictDirect) {
        for (const ArgItem &a : args) {
            if (a.isRange) {
                const Sheet &sh = m_wb.sheet(a.sheetIdx);
                const int maxR = std::min(a.range.bottom, sh.rowCount - 1);
                const int maxC = std::min(a.range.right, sh.colCount - 1);
                // Iterate sparse cells when range is huge
                const qint64 area = qint64(maxR - a.range.top + 1) * qint64(maxC - a.range.left + 1);
                if (area > 5000) {
                    for (auto it = sh.cells.cbegin(); it != sh.cells.cend(); ++it) {
                        int r = keyRow(it.key());
                        int c = keyCol(it.key());
                        if (r < a.range.top || r > maxR || c < a.range.left || c > maxC)
                            continue;
                        CellValue v = m_resolveCell(a.sheetIdx, r, c);
                        if (const auto *err = std::get_if<CellError>(&v))
                            return *err;
                        if (const auto *d = std::get_if<double>(&v))
                            nums.push_back(*d);
                    }
                } else {
                    for (int r = a.range.top; r <= maxR; ++r) {
                        for (int c = a.range.left; c <= maxC; ++c) {
                            if (!sh.findCell(r, c))
                                continue;
                            CellValue v = m_resolveCell(a.sheetIdx, r, c);
                            if (const auto *err = std::get_if<CellError>(&v))
                                return *err;
                            if (const auto *d = std::get_if<double>(&v))
                                nums.push_back(*d);
                        }
                    }
                }
            } else {
                if (const auto *err = std::get_if<CellError>(&a.value))
                    return *err;
                if (const auto *d = std::get_if<double>(&a.value)) {
                    nums.push_back(*d);
                } else if (strictDirect) {
                    double dVal = 0;
                    CellError e = CellError::None;
                    if (!toNumber(a.value, dVal, e))
                        return e;
                    if (!std::holds_alternative<std::monostate>(a.value))
                        nums.push_back(dVal);
                }
            }
        }
        return CellError::None;
    }

    CellValue evalFunction(const QString &name, const QVector<ArgItem> &args) {
        if (name == QStringLiteral("SUM")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            double s = 0.0;
            for (double d : nums)
                s += d;
            return s;
        }
        if (name == QStringLiteral("AVERAGE") || name == QStringLiteral("AVG")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            if (nums.isEmpty())
                return CellError::DivZero;
            double s = 0.0;
            for (double d : nums)
                s += d;
            return s / static_cast<double>(nums.size());
        }
        if (name == QStringLiteral("MIN")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            if (nums.isEmpty())
                return 0.0;
            return *std::min_element(nums.cbegin(), nums.cend());
        }
        if (name == QStringLiteral("MAX")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            if (nums.isEmpty())
                return 0.0;
            return *std::max_element(nums.cbegin(), nums.cend());
        }
        if (name == QStringLiteral("COUNT")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, false); e != CellError::None)
                return e;
            return static_cast<double>(nums.size());
        }
        if (name == QStringLiteral("COUNTA")) {
            int count = 0;
            for (const ArgItem &a : args) {
                if (a.isRange) {
                    const Sheet &sh = m_wb.sheet(a.sheetIdx);
                    for (int r = a.range.top; r <= std::min(a.range.bottom, sh.rowCount - 1); ++r) {
                        for (int c = a.range.left; c <= std::min(a.range.right, sh.colCount - 1); ++c) {
                            const CellData *cd = sh.findCell(r, c);
                            if (cd && !cd->rawInput.isEmpty())
                                ++count;
                        }
                    }
                } else if (!std::holds_alternative<std::monostate>(a.value)) {
                    if (const auto *s = std::get_if<QString>(&a.value)) {
                        if (!s->isEmpty())
                            ++count;
                    } else {
                        ++count;
                    }
                }
            }
            return static_cast<double>(count);
        }
        if (name == QStringLiteral("MEDIAN")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            if (nums.isEmpty())
                return CellError::Value;
            std::sort(nums.begin(), nums.end());
            const int mid = nums.size() / 2;
            return (nums.size() % 2 == 1) ? nums[mid] : 0.5 * (nums[mid - 1] + nums[mid]);
        }
        if (name == QStringLiteral("PRODUCT")) {
            QVector<double> nums;
            if (auto e = collectNumbers(args, nums, true); e != CellError::None)
                return e;
            if (nums.isEmpty())
                return 0.0;
            double p = 1.0;
            for (double d : nums)
                p *= d;
            return p;
        }
        if (name == QStringLiteral("IF")) {
            if (args.size() < 2 || args.size() > 3)
                return CellError::Value;
            bool cond = false;
            CellError err = CellError::None;
            if (!toBool(args[0].value, cond, err))
                return err;
            if (cond)
                return args[1].value;
            return (args.size() == 3) ? args[2].value : CellValue(false);
        }
        if (name == QStringLiteral("AND")) {
            bool res = true;
            for (const ArgItem &a : args) {
                bool b = false;
                CellError err = CellError::None;
                if (!toBool(a.value, b, err))
                    return err;
                res = res && b;
            }
            return res;
        }
        if (name == QStringLiteral("OR")) {
            bool res = false;
            for (const ArgItem &a : args) {
                bool b = false;
                CellError err = CellError::None;
                if (!toBool(a.value, b, err))
                    return err;
                res = res || b;
            }
            return res;
        }
        if (name == QStringLiteral("NOT")) {
            if (args.size() != 1)
                return CellError::Value;
            bool b = false;
            CellError err = CellError::None;
            if (!toBool(args[0].value, b, err))
                return err;
            return !b;
        }
        if (name == QStringLiteral("ROUND")) {
            if (args.isEmpty() || args.size() > 2)
                return CellError::Value;
            double v = 0, dec = 0;
            CellError err = CellError::None;
            if (!toNumber(args[0].value, v, err))
                return err;
            if (args.size() == 2 && !toNumber(args[1].value, dec, err))
                return err;
            const double factor = std::pow(10.0, std::round(dec));
            return std::round(v * factor) / factor;
        }
        if (name == QStringLiteral("ABS")) {
            if (args.size() != 1)
                return CellError::Value;
            double v = 0;
            CellError err = CellError::None;
            if (!toNumber(args[0].value, v, err))
                return err;
            return std::abs(v);
        }
        if (name == QStringLiteral("SQRT")) {
            if (args.size() != 1)
                return CellError::Value;
            double v = 0;
            CellError err = CellError::None;
            if (!toNumber(args[0].value, v, err))
                return err;
            if (v < 0.0)
                return CellError::Value;
            return std::sqrt(v);
        }
        if (name == QStringLiteral("POWER")) {
            if (args.size() != 2)
                return CellError::Value;
            double a = 0, b = 0;
            CellError err = CellError::None;
            if (!toNumber(args[0].value, a, err))
                return err;
            if (!toNumber(args[1].value, b, err))
                return err;
            const double r = std::pow(a, b);
            if (std::isnan(r) || std::isinf(r))
                return CellError::Value;
            return r;
        }
        if (name == QStringLiteral("CONCAT") || name == QStringLiteral("CONCATENATE")) {
            QString out;
            for (const ArgItem &a : args) {
                if (a.isRange) {
                    const Sheet &sh = m_wb.sheet(a.sheetIdx);
                    for (int r = a.range.top; r <= std::min(a.range.bottom, sh.rowCount - 1); ++r) {
                        for (int c = a.range.left; c <= std::min(a.range.right, sh.colCount - 1); ++c) {
                            CellValue v = m_resolveCell(a.sheetIdx, r, c);
                            if (const auto *e = std::get_if<CellError>(&v))
                                return *e;
                            out += toString(v);
                        }
                    }
                } else {
                    if (const auto *e = std::get_if<CellError>(&a.value))
                        return *e;
                    out += toString(a.value);
                }
            }
            return out;
        }
        if (name == QStringLiteral("TODAY")) {
            return dateToExcelSerial(QDate::currentDate());
        }
        if (name == QStringLiteral("LEN")) {
            if (args.size() != 1)
                return CellError::Value;
            if (const auto *e = std::get_if<CellError>(&args[0].value))
                return *e;
            return static_cast<double>(toString(args[0].value).size());
        }
        if (name == QStringLiteral("UPPER")) {
            if (args.size() != 1)
                return CellError::Value;
            if (const auto *e = std::get_if<CellError>(&args[0].value))
                return *e;
            return toString(args[0].value).toUpper();
        }
        if (name == QStringLiteral("LOWER")) {
            if (args.size() != 1)
                return CellError::Value;
            if (const auto *e = std::get_if<CellError>(&args[0].value))
                return *e;
            return toString(args[0].value).toLower();
        }

        return CellError::Name;
    }

    const QVector<Token> &m_toks;
    Workbook &m_wb;
    int m_curSheet = 0;
    int m_pos = 0;
    std::function<CellValue(int, int, int)> m_resolveCell;
};

} // namespace

FormulaEngine::FormulaEngine(Workbook &wb) : m_wb(wb) {}

void FormulaEngine::recalculateAll() {
    m_state.clear();
    m_cache.clear();
    m_activeTracking = true;

    for (int s = 0; s < m_wb.sheetCount(); ++s) {
        Sheet &sh = m_wb.sheet(s);
        QVector<quint64> formulaKeys;
        for (auto it = sh.cells.begin(); it != sh.cells.end(); ++it) {
            if (it.value().isFormula()) {
                formulaKeys.push_back(it.key());
            } else {
                bool isDate = false;
                CellData &mut = it.value();
                if (std::holds_alternative<std::monostate>(mut.computed) && !mut.rawInput.isEmpty())
                    mut.computed = parseRawLiteral(mut.rawInput, isDate);
            }
        }
        for (quint64 k : formulaKeys) {
            CellId id{s, keyRow(k), keyCol(k)};
            CellValue v = evalCell(id);
            if (CellData *cd = sh.findCell(id.row, id.col))
                cd->computed = std::move(v);
        }
    }
    m_activeTracking = false;
}

CellValue FormulaEngine::evaluateFormula(int sheetIdx, const QString &formula, int originRow, int originCol) {
    m_state.clear();
    m_cache.clear();
    m_activeTracking = false;
    if (originRow >= 0 && originCol >= 0) {
        m_state.insert(CellId{sheetIdx, originRow, originCol}, EvalState::Visiting);
    }
    const QString expr = formula.startsWith(QLatin1Char('=')) ? formula.mid(1) : formula;
    const auto toks = tokenize(expr);
    Parser parser(toks, m_wb, sheetIdx, [this](int s, int r, int c) {
        return evalCell(CellId{s, r, c});
    });
    return parser.parse();
}

CellValue FormulaEngine::evalCell(const CellId &id) {
    if (id.sheet < 0 || id.sheet >= m_wb.sheetCount())
        return CellError::Ref;
    const Sheet &sh = m_wb.sheet(id.sheet);
    if (id.row < 0 || id.col < 0)
        return CellError::Ref;

    const CellData *cd = sh.findCell(id.row, id.col);
    if (!cd || cd->rawInput.isEmpty())
        return std::monostate{};

    if (!cd->isFormula())
        return cd->computed;

    const auto stIt = m_state.constFind(id);
    if (stIt != m_state.cend()) {
        if (*stIt == EvalState::Visiting)
            return CellError::Circ;
        if (*stIt == EvalState::Visited)
            return m_cache.value(id);
    }

    m_state.insert(id, EvalState::Visiting);
    const QString expr = cd->rawInput.mid(1);
    const auto toks = tokenize(expr);
    Parser parser(toks, m_wb, id.sheet, [this](int s, int r, int c) {
        return evalCell(CellId{s, r, c});
    });
    CellValue result = parser.parse();
    m_state.insert(id, EvalState::Visited);
    m_cache.insert(id, result);
    if (m_activeTracking) {
        if (CellData *mut = m_wb.sheet(id.sheet).findCell(id.row, id.col))
            mut->computed = result;
    }
    return result;
}

} // namespace omagrid
