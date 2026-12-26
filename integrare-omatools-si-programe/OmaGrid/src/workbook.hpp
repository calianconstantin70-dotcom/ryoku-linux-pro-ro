#pragma once

#include "i18n.hpp"

#include <QColor>
#include <QDate>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include <cstdint>
#include <optional>
#include <variant>

namespace omagrid {

enum class CellError {
    None = 0,
    DivZero,
    Ref,
    Circ,
    Name,
    Value,
    NA
};

using CellValue = std::variant<std::monostate, double, QString, bool, CellError>;

enum class NumberFormat {
    General = 0,
    Number,
    CurrencyRON,
    CurrencyEUR,
    CurrencyGBP,
    Percent,
    Date
};

enum class HAlign {
    Auto = 0,
    Left,
    Center,
    Right
};

struct CellAddr {
    int row = 0;
    int col = 0;
    bool operator==(const CellAddr &o) const = default;
};

struct CellRange {
    int top = 0;
    int left = 0;
    int bottom = 0;
    int right = 0;
    bool operator==(const CellRange &o) const = default;
};

struct CellStyle {
    QString fontFamily;
    int fontSize = 11;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    QColor textColor;
    QColor bgColor;
    HAlign hAlign = HAlign::Auto;
    bool border = false;
    NumberFormat numFmt = NumberFormat::General;
    int decimals = 2;

    bool operator==(const CellStyle &o) const = default;
    bool isDefault() const;
};

struct CellData {
    QString rawInput;
    CellValue computed;
    CellStyle style;
    bool hasStyle = false;

    bool isEmpty() const { return rawInput.isEmpty() && !hasStyle; }
    bool isFormula() const { return rawInput.startsWith(QLatin1Char('=')); }
};

inline quint64 cellKey(int row, int col) {
    return (static_cast<quint64>(static_cast<quint32>(row)) << 32) |
           static_cast<quint32>(col);
}

inline int keyRow(quint64 key) { return static_cast<int>(key >> 32); }
inline int keyCol(quint64 key) { return static_cast<int>(key & 0xFFFFFFFFu); }

QString colToLetters(int col);
int lettersToCol(QStringView letters);
QString formatAddress(int row, int col, bool absCol = false, bool absRow = false);
std::optional<CellAddr> parseAddress(QStringView text);
QString errorToString(CellError err);
QString errorTooltip(CellError err);

// Formatting / parsing helpers
QString formatCellValue(const CellValue &val, const CellStyle &style);
QString formatPlainNumber(double v, int decimals = 2);
CellValue parseRawLiteral(const QString &raw, bool &isDateOut);
bool tryParseDouble(const QString &text, double &out);
double dateToExcelSerial(const QDate &d);
QDate excelSerialToDate(double serial);

struct Sheet {
    QString name;
    int rowCount = 2000;
    int colCount = 52;
    QHash<quint64, CellData> cells;
    QHash<int, int> colWidths;
    QHash<int, int> rowHeights;

    void ensureCapacity(int row, int col);
    CellData *findCell(int row, int col);
    const CellData *findCell(int row, int col) const;
    CellData &cellRef(int row, int col);
    void removeEmptyCell(int row, int col);
    int maxUsedRow() const;
    int maxUsedCol() const;
    int colWidth(int col) const;
    int rowHeight(int row) const;
};

struct SelectionStats {
    int totalCells = 0;
    int nonEmptyCount = 0;
    int numericCount = 0;
    double sum = 0.0;
    double avg = 0.0;
    double min = 0.0;
    double max = 0.0;
};

enum class TemplateKind {
    BudgetRON,
    InvoiceRO,
    Inventory,
    Grades
};

class Workbook {
public:
    Workbook();

    void resetNew(const QString &firstSheetName = QString());
    void loadTemplate(TemplateKind kind);

    int sheetCount() const { return m_sheets.size(); }
    int activeSheetIndex() const { return m_activeSheet; }
    void setActiveSheetIndex(int idx);

    Sheet &sheet(int idx) { return m_sheets[idx]; }
    const Sheet &sheet(int idx) const { return m_sheets[idx]; }
    Sheet &activeSheet() { return m_sheets[m_activeSheet]; }
    const Sheet &activeSheet() const { return m_sheets[m_activeSheet]; }

    int findSheetByName(const QString &name) const;
    int addSheet(const QString &name = QString());
    bool renameSheet(int idx, const QString &newName);
    int duplicateSheet(int idx);
    bool deleteSheet(int idx);

    void setCellInput(int sheetIdx, int row, int col, const QString &raw, bool recordUndo = true);
    void setCellStyle(int sheetIdx, int row, int col, const CellStyle &style, bool recordUndo = true);
    void applyRangeStyle(int sheetIdx, const CellRange &range,
                         const std::function<void(CellStyle &)> &mutator,
                         bool recordUndo = true);
    void clearRange(int sheetIdx, const CellRange &range, bool recordUndo = true);
    void insertRow(int sheetIdx, int atRow, bool recordUndo = true);
    void deleteRow(int sheetIdx, int atRow, bool recordUndo = true);
    void insertColumn(int sheetIdx, int atCol, bool recordUndo = true);
    void deleteColumn(int sheetIdx, int atCol, bool recordUndo = true);
    void sortByColumn(int sheetIdx, int col, bool ascending,
                      int headerRow = 0, bool recordUndo = true);

    void recalculateAll();
    SelectionStats computeSelectionStats(int sheetIdx, const QVector<CellRange> &ranges) const;

    // Undo / Redo (bounded snapshot stack)
    void pushUndoSnapshot();
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    bool undo();
    bool redo();
    void clearHistory();

    bool isDirty() const { return m_dirty; }
    void setDirty(bool d) { m_dirty = d; }
    QString filePath() const { return m_filePath; }
    void setFilePath(const QString &p) { m_filePath = p; }

    QString uniqueSheetName(const QString &base) const;

private:
    struct Snapshot {
        QVector<Sheet> sheets;
        int activeSheet = 0;
    };

    Snapshot takeSnapshot() const { return {m_sheets, m_activeSheet}; }
    void restoreSnapshot(const Snapshot &s);

    QVector<Sheet> m_sheets;
    int m_activeSheet = 0;
    QVector<Snapshot> m_undoStack;
    QVector<Snapshot> m_redoStack;
    static constexpr int kMaxUndo = 64;
    bool m_dirty = false;
    QString m_filePath;
};

} // namespace omagrid
