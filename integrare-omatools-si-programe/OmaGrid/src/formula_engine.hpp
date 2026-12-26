#pragma once

#include "workbook.hpp"

#include <QHash>
#include <QVector>

namespace omagrid {

class FormulaEngine {
public:
    explicit FormulaEngine(Workbook &wb);

    void recalculateAll();
    CellValue evaluateFormula(int sheetIdx, const QString &formula, int originRow = -1, int originCol = -1);

private:
    struct CellId {
        int sheet = 0;
        int row = 0;
        int col = 0;
        bool operator==(const CellId &o) const = default;
    };

    friend size_t qHash(const CellId &id, size_t seed) noexcept;

    enum class EvalState { Unvisited, Visiting, Visited };

    CellValue evalCell(const CellId &id);

    Workbook &m_wb;
    QHash<CellId, EvalState> m_state;
    QHash<CellId, CellValue> m_cache;
    bool m_activeTracking = false;
};

inline size_t qHash(const FormulaEngine::CellId &id, size_t seed = 0) noexcept {
    size_t h = seed;
    h ^= static_cast<size_t>(id.sheet) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    h ^= static_cast<size_t>(id.row) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    h ^= static_cast<size_t>(id.col) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    return h;
}

} // namespace omagrid
