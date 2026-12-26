#include "sheet_model.hpp"
#include "theme.hpp"

#include <QApplication>
#include <QBrush>
#include <QFont>
#include <QLineEdit>
#include <QPainter>

namespace omagrid {

SheetModel::SheetModel(Workbook *wb, QObject *parent)
    : QAbstractTableModel(parent), m_wb(wb) {}

int SheetModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid() || !m_wb)
        return 0;
    return m_wb->activeSheet().rowCount;
}

int SheetModel::columnCount(const QModelIndex &parent) const {
    if (parent.isValid() || !m_wb)
        return 0;
    return m_wb->activeSheet().colCount;
}

QVariant SheetModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || !m_wb)
        return {};
    const Sheet &sh = m_wb->activeSheet();
    const CellData *cd = sh.findCell(index.row(), index.column());
    if (!cd) {
        if (role == Qt::TextAlignmentRole)
            return static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft);
        return {};
    }

    switch (role) {
    case Qt::DisplayRole:
        return formatCellValue(cd->computed, cd->style);
    case Qt::EditRole:
        return cd->rawInput;
    case Qt::FontRole: {
        QFont f = QApplication::font();
        if (!cd->style.fontFamily.isEmpty())
            f.setFamily(cd->style.fontFamily);
        f.setPointSize(std::max(6, cd->style.fontSize));
        f.setBold(cd->style.bold);
        f.setItalic(cd->style.italic);
        f.setUnderline(cd->style.underline);
        return f;
    }
    case Qt::ForegroundRole: {
        if (const auto *err = std::get_if<CellError>(&cd->computed)) {
            Q_UNUSED(err);
            return QBrush(theme::kError);
        }
        // Subtle semantic status coloring for Romanian/English status words
        if (const auto *sv = std::get_if<QString>(&cd->computed)) {
            if (*sv == QStringLiteral("Depășire") || *sv == QStringLiteral("Atenție") ||
                *sv == QStringLiteral("Comandă urgent") || *sv == QStringLiteral("Warning"))
                return QBrush(theme::kWarn);
            if (*sv == QStringLiteral("Respins") || *sv == QStringLiteral("Over"))
                return QBrush(theme::kError);
        }
        if (cd->style.textColor.isValid())
            return QBrush(cd->style.textColor);
        return QBrush(theme::kText);
    }
    case Qt::BackgroundRole:
        if (cd->style.bgColor.isValid())
            return QBrush(cd->style.bgColor);
        return {};
    case Qt::TextAlignmentRole: {
        Qt::Alignment a = Qt::AlignVCenter;
        switch (cd->style.hAlign) {
        case HAlign::Left:   a |= Qt::AlignLeft; break;
        case HAlign::Center: a |= Qt::AlignHCenter; break;
        case HAlign::Right:  a |= Qt::AlignRight; break;
        case HAlign::Auto:
            if (std::holds_alternative<double>(cd->computed))
                a |= Qt::AlignRight;
            else if (std::holds_alternative<bool>(cd->computed) ||
                     std::holds_alternative<CellError>(cd->computed))
                a |= Qt::AlignHCenter;
            else
                a |= Qt::AlignLeft;
            break;
        }
        return static_cast<int>(a);
    }
    case Qt::ToolTipRole: {
        if (const auto *err = std::get_if<CellError>(&cd->computed)) {
            return errorTooltip(*err) + (cd->isFormula() ? (QStringLiteral("\n") + cd->rawInput) : QString());
        }
        if (cd->isFormula())
            return cd->rawInput;
        return {};
    }
    case BorderRole:
        return cd->style.border;
    default:
        return {};
    }
}

QVariant SheetModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role == Qt::DisplayRole) {
        if (orientation == Qt::Horizontal)
            return colToLetters(section);
        return section + 1;
    }
    if (role == Qt::TextAlignmentRole)
        return static_cast<int>(Qt::AlignCenter);
    return {};
}

bool SheetModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || !m_wb || role != Qt::EditRole)
        return false;
    const QString raw = value.toString();
    m_wb->setCellInput(m_wb->activeSheetIndex(), index.row(), index.column(), raw, true);
    // Formulas may affect any dependent cell across the sheet
    emit dataChanged(this->index(0, 0),
                     this->index(std::max(0, rowCount() - 1), std::max(0, columnCount() - 1)),
                     {Qt::DisplayRole, Qt::EditRole, Qt::ForegroundRole, Qt::TextAlignmentRole, Qt::ToolTipRole});
    emit workbookEdited();
    return true;
}

Qt::ItemFlags SheetModel::flags(const QModelIndex &index) const {
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

void SheetModel::notifyAllChanged() {
    beginResetModel();
    endResetModel();
}

void SheetModel::notifySheetSwitched() {
    beginResetModel();
    endResetModel();
}

void SheetModel::notifyRangeChanged(const CellRange &rg) {
    if (rowCount() == 0 || columnCount() == 0)
        return;
    const int r0 = std::clamp(rg.top, 0, rowCount() - 1);
    const int c0 = std::clamp(rg.left, 0, columnCount() - 1);
    const int r1 = std::clamp(rg.bottom, 0, rowCount() - 1);
    const int c1 = std::clamp(rg.right, 0, columnCount() - 1);
    emit dataChanged(index(r0, c0), index(r1, c1));
}

void SheetModel::expandRowsIfNeeded(int minRows) {
    if (!m_wb)
        return;
    Sheet &sh = m_wb->activeSheet();
    if (minRows <= sh.rowCount)
        return;
    const int oldRows = sh.rowCount;
    beginInsertRows(QModelIndex(), oldRows, minRows - 1);
    sh.rowCount = minRows;
    endInsertRows();
}

void SheetModel::expandColsIfNeeded(int minCols) {
    if (!m_wb)
        return;
    Sheet &sh = m_wb->activeSheet();
    if (minCols <= sh.colCount)
        return;
    const int oldCols = sh.colCount;
    beginInsertColumns(QModelIndex(), oldCols, minCols - 1);
    sh.colCount = minCols;
    endInsertColumns();
}

GridCellDelegate::GridCellDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

void GridCellDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                             const QModelIndex &index) const {
    QStyledItemDelegate::paint(painter, option, index);

    painter->save();
    if (index.data(SheetModel::BorderRole).toBool()) {
        painter->setPen(QPen(QColor(QStringLiteral("#3B4A62")), 1));
        painter->drawRect(option.rect.adjusted(0, 0, -1, -1));
    }
    if (option.state & QStyle::State_HasFocus) {
        painter->setPen(QPen(theme::kAccent, 2));
        painter->drawRect(option.rect.adjusted(1, 1, -1, -1));
    }
    painter->restore();
}

QWidget *GridCellDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const {
    Q_UNUSED(option);
    Q_UNUSED(index);
    auto *ed = new QLineEdit(parent);
    ed->setStyleSheet(QStringLiteral(
        "QLineEdit { background:#0B0E13; color:#E6ECF5; border:2px solid #4F8CFF; "
        "padding:0 4px; font-family:'JetBrains Mono','DejaVu Sans Mono',monospace; font-size:12px; }"));
    return ed;
}

void GridCellDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const {
    if (auto *ed = qobject_cast<QLineEdit *>(editor)) {
        ed->setText(index.data(Qt::EditRole).toString());
    } else {
        QStyledItemDelegate::setEditorData(editor, index);
    }
}

} // namespace omagrid
