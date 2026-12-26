#pragma once

#include "workbook.hpp"

#include <QAbstractTableModel>
#include <QStyledItemDelegate>

namespace omagrid {

class SheetModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit SheetModel(Workbook *wb, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    void notifyAllChanged();
    void notifySheetSwitched();
    void notifyRangeChanged(const CellRange &rg);
    void expandRowsIfNeeded(int minRows);
    void expandColsIfNeeded(int minCols);

    Workbook *workbook() const { return m_wb; }
    void detachWorkbook() { m_wb = nullptr; }

    static constexpr int BorderRole = Qt::UserRole + 10;

signals:
    void workbookEdited();

private:
    Workbook *m_wb = nullptr;
};

class GridCellDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit GridCellDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
};

} // namespace omagrid
