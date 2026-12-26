#pragma once

#include "workbook.hpp"

#include <QComboBox>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QVector>
#include <QWidget>

namespace omagrid {

enum class ChartType {
    Bar = 0,
    Line,
    Pie
};

struct ChartSeries {
    QString name;
    QVector<double> values;
    QColor color;
};

struct ChartDataset {
    QString title;
    QStringList categories;
    QVector<ChartSeries> series;
    bool isEmpty() const { return series.isEmpty() || categories.isEmpty(); }
};

class ChartCanvas : public QWidget {
    Q_OBJECT
public:
    explicit ChartCanvas(QWidget *parent = nullptr);

    void setDataset(const ChartDataset &ds);
    void setChartType(ChartType t);
    void setChartTitle(const QString &title);
    ChartType chartType() const { return m_type; }
    const ChartDataset &dataset() const { return m_data; }

    void paintChart(QPainter &p, const QRect &rect) const;
    QPixmap renderToPixmap(const QSize &size) const;

protected:
    void paintEvent(QPaintEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void leaveEvent(QEvent *ev) override;

private:
    struct HitRegion {
        QRectF rect;
        QString label;
    };

    ChartDataset m_data;
    ChartType m_type = ChartType::Bar;
    mutable QVector<HitRegion> m_hits;
    int m_hoverIdx = -1;
};

class ChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit ChartWidget(QWidget *parent = nullptr);

    void updateFromRange(const Workbook &wb, int sheetIdx, const CellRange &range);
    void updateAuto(const Workbook &wb, int sheetIdx);
    void setChartType(ChartType t);
    QPixmap renderToPixmap(const QSize &size) const;
    void retranslate();

    static ChartDataset extractDataset(const Workbook &wb, int sheetIdx, const CellRange &range);

signals:
    void refreshRequested();
    void statusMessage(const QString &msg);

private:
    QLineEdit *m_titleEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_exportBtn = nullptr;
    ChartCanvas *m_canvas = nullptr;
};

} // namespace omagrid
