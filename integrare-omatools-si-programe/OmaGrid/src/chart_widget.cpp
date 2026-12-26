#include "chart_widget.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace omagrid {

namespace {
const QVector<QColor> &paletteColors() {
    static const QVector<QColor> kColors = {
        QColor(QStringLiteral("#4F8CFF")),
        QColor(QStringLiteral("#22C55E")),
        QColor(QStringLiteral("#F59E0B")),
        QColor(QStringLiteral("#A855F7")),
        QColor(QStringLiteral("#06B6D4")),
        QColor(QStringLiteral("#EF4444")),
        QColor(QStringLiteral("#EC4899")),
        QColor(QStringLiteral("#84CC16")),
    };
    return kColors;
}
} // namespace

ChartCanvas::ChartCanvas(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumHeight(210);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ChartCanvas::setDataset(const ChartDataset &ds) {
    m_data = ds;
    m_hoverIdx = -1;
    update();
}

void ChartCanvas::setChartType(ChartType t) {
    m_type = t;
    m_hoverIdx = -1;
    update();
}

void ChartCanvas::setChartTitle(const QString &title) {
    m_data.title = title;
    update();
}

QPixmap ChartCanvas::renderToPixmap(const QSize &size) const {
    QPixmap pm(size);
    pm.fill(theme::kCanvas);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    paintChart(p, QRect(QPoint(0, 0), size));
    return pm;
}

void ChartCanvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    paintChart(p, rect());
}

void ChartCanvas::mouseMoveEvent(QMouseEvent *ev) {
    int found = -1;
    for (int i = 0; i < m_hits.size(); ++i) {
        if (m_hits[i].rect.contains(ev->position())) {
            found = i;
            break;
        }
    }
    if (found != m_hoverIdx) {
        m_hoverIdx = found;
        update();
    }
    if (found >= 0) {
        QToolTip::showText(ev->globalPosition().toPoint(), m_hits[found].label, this);
    } else {
        QToolTip::hideText();
    }
}

void ChartCanvas::leaveEvent(QEvent *) {
    if (m_hoverIdx >= 0) {
        m_hoverIdx = -1;
        update();
    }
    QToolTip::hideText();
}

void ChartCanvas::paintChart(QPainter &p, const QRect &rect) const {
    m_hits.clear();
    p.fillRect(rect, theme::kPanel);

    // Outer subtle card border
    p.setPen(QPen(theme::kBorder, 1));
    p.drawRoundedRect(rect.adjusted(1, 1, -2, -2), 6, 6);

    const QString title = m_data.title.isEmpty() ? trs("chart.default_title") : m_data.title;
    QFont tf = font();
    tf.setPointSize(11);
    tf.setBold(true);
    p.setFont(tf);
    p.setPen(theme::kText);
    p.drawText(QRect(rect.left() + 14, rect.top() + 10, rect.width() - 28, 22),
               Qt::AlignLeft | Qt::AlignVCenter, title);

    if (m_data.isEmpty()) {
        QFont ef = font();
        ef.setPointSize(10);
        p.setFont(ef);
        p.setPen(theme::kMuted);
        p.drawText(rect.adjusted(20, 40, -20, -20), Qt::AlignCenter | Qt::TextWordWrap,
                   trs("chart.no_data"));
        return;
    }

    const int legendH = 26;
    const QRect plotArea(rect.left() + 54, rect.top() + 42,
                         std::max(80, rect.width() - 72),
                         std::max(80, rect.height() - 42 - legendH - 36));
    const QRect legendRect(rect.left() + 14, rect.bottom() - legendH - 4,
                           rect.width() - 28, legendH);

    const auto &pal = paletteColors();

    if (m_type == ChartType::Pie) {
        const auto &ser = m_data.series.first();
        double total = 0.0;
        for (double v : ser.values)
            total += std::max(0.0, v);
        if (total <= 1e-12) {
            p.setPen(theme::kMuted);
            p.drawText(plotArea, Qt::AlignCenter, trs("chart.no_data"));
            return;
        }
        const int side = std::min(plotArea.width(), plotArea.height());
        const QRect pieRect(rect.center().x() - side / 2, plotArea.top() + (plotArea.height() - side) / 2, side, side);
        double startDeg = 90.0;
        for (int i = 0; i < ser.values.size() && i < m_data.categories.size(); ++i) {
            const double val = std::max(0.0, ser.values[i]);
            if (val <= 0.0)
                continue;
            const double spanDeg = 360.0 * (val / total);
            const QColor col = pal[i % pal.size()];
            p.setBrush(col);
            p.setPen(QPen(theme::kPanel, 2));
            p.drawPie(pieRect, static_cast<int>(startDeg * 16), static_cast<int>(-spanDeg * 16));

            const double midRad = (startDeg - spanDeg * 0.5) * 3.141592653589793 / 180.0;
            const double rHit = side * 0.34;
            const QPointF pt(pieRect.center().x() + std::cos(midRad) * rHit,
                             pieRect.center().y() - std::sin(midRad) * rHit);
            const double pct = (val / total) * 100.0;
            m_hits.push_back({QRectF(pt.x() - 22, pt.y() - 22, 44, 44),
                              QStringLiteral("%1: %2 (%3%)")
                                  .arg(m_data.categories[i], formatPlainNumber(val, 1),
                                       QString::number(pct, 'f', 1))});
            startDeg -= spanDeg;
        }
        // Subtle donut hole for modern studio look
        const int hole = side * 44 / 100;
        QRect holeRect(pieRect.center().x() - hole / 2, pieRect.center().y() - hole / 2, hole, hole);
        p.setBrush(theme::kPanel);
        p.setPen(Qt::NoPen);
        p.drawEllipse(holeRect);
        QFont cf = font();
        cf.setPointSize(9);
        cf.setBold(true);
        p.setFont(cf);
        p.setPen(theme::kText);
        p.drawText(holeRect, Qt::AlignCenter, formatPlainNumber(total, 0));

        // Compact legend for pie categories
        int lx = legendRect.left();
        QFont lf = font();
        lf.setPointSize(8);
        p.setFont(lf);
        for (int i = 0; i < std::min(6, int(m_data.categories.size())); ++i) {
            const QColor col = pal[i % pal.size()];
            p.fillRect(lx, legendRect.top() + 8, 9, 9, col);
            QString lbl = m_data.categories[i];
            if (lbl.size() > 14) lbl = lbl.left(13) + QStringLiteral("…");
            p.setPen(theme::kMuted);
            const int tw = p.fontMetrics().horizontalAdvance(lbl);
            if (lx + 14 + tw > legendRect.right()) break;
            p.drawText(lx + 13, legendRect.top(), tw + 4, legendH, Qt::AlignVCenter | Qt::AlignLeft, lbl);
            lx += tw + 22;
        }
        return;
    }

    // Bar / Line shared axes
    double minV = 0.0;
    double maxV = 0.0;
    for (const auto &s : m_data.series) {
        for (double v : s.values) {
            minV = std::min(minV, v);
            maxV = std::max(maxV, v);
        }
    }
    if (std::abs(maxV - minV) < 1e-9)
        maxV = minV + 10.0;
    else
        maxV += (maxV - minV) * 0.12;
    if (minV < 0.0)
        minV -= (maxV - minV) * 0.08;

    const auto yFor = [&](double val) -> double {
        const double t = (val - minV) / (maxV - minV);
        return plotArea.bottom() - t * plotArea.height();
    };

    // Gridlines & Y labels
    QFont af = font();
    af.setPointSize(8);
    p.setFont(af);
    constexpr int kTicks = 4;
    for (int i = 0; i <= kTicks; ++i) {
        const double v = minV + (maxV - minV) * (double(i) / kTicks);
        const double y = yFor(v);
        p.setPen(QPen(theme::kGridLine, 1, i == 0 ? Qt::SolidLine : Qt::DashLine));
        p.drawLine(QPointF(plotArea.left(), y), QPointF(plotArea.right(), y));
        p.setPen(theme::kMuted);
        QString label = (std::abs(v) >= 1000.0)
                            ? (QString::number(v / 1000.0, 'f', 1) + QLatin1Char('k'))
                            : QString::number(v, 'f', std::abs(v) < 10 ? 1 : 0);
        p.drawText(QRectF(rect.left() + 4, y - 9, plotArea.left() - rect.left() - 10, 18),
                   Qt::AlignRight | Qt::AlignVCenter, label);
    }

    const int nCats = m_data.categories.size();
    const int nSer = m_data.series.size();
    const double slotW = double(plotArea.width()) / std::max(1, nCats);

    // X labels — auto-elide to slot width so labels never collide
    p.setPen(theme::kMuted);
    const QFontMetrics fmX(af);
    const int labelStep = (slotW < 42.0) ? 2 : 1;
    const double availLabelW = std::max(28.0, slotW * labelStep - 6.0);
    for (int i = 0; i < nCats; i += labelStep) {
        const QString cat = fmX.elidedText(m_data.categories[i], Qt::ElideRight,
                                           static_cast<int>(availLabelW));
        const QRectF xr(plotArea.left() + i * slotW - (labelStep > 1 ? slotW * 0.25 : 0.0),
                        plotArea.bottom() + 6, slotW * labelStep, 20);
        p.drawText(xr, Qt::AlignHCenter | Qt::AlignTop, cat);
    }

    const double baseY = yFor(0.0);

    if (m_type == ChartType::Bar) {
        const double groupW = slotW * 0.72;
        const double barW = std::max(4.0, groupW / std::max(1, nSer));
        for (int s = 0; s < nSer; ++s) {
            const auto &ser = m_data.series[s];
            const QColor col = ser.color.isValid() ? ser.color : pal[s % pal.size()];
            for (int i = 0; i < nCats && i < ser.values.size(); ++i) {
                const double v = ser.values[i];
                const double yTop = yFor(std::max(0.0, v));
                const double yBot = yFor(std::min(0.0, v));
                const double x = plotArea.left() + i * slotW + (slotW - groupW) * 0.5 + s * barW + 1.0;
                const QRectF br(x, yTop, std::max(2.0, barW - 2.0), std::max(1.5, yBot - yTop));
                const bool hovered = (m_hits.size() == m_hoverIdx);
                p.setBrush(hovered ? col.lighter(120) : col);
                p.setPen(Qt::NoPen);
                p.drawRoundedRect(br, 2.5, 2.5);
                m_hits.push_back({br, QStringLiteral("%1 • %2: %3")
                                          .arg(m_data.categories[i], ser.name, formatPlainNumber(v, 2))});
            }
        }
    } else {
        // Line chart with soft area fill for first series
        for (int s = 0; s < nSer; ++s) {
            const auto &ser = m_data.series[s];
            const QColor col = ser.color.isValid() ? ser.color : pal[s % pal.size()];
            QVector<QPointF> pts;
            for (int i = 0; i < nCats && i < ser.values.size(); ++i) {
                const double x = plotArea.left() + i * slotW + slotW * 0.5;
                const double y = yFor(ser.values[i]);
                pts.push_back({x, y});
            }
            if (pts.isEmpty())
                continue;
            QPainterPath linePath;
            linePath.moveTo(pts.first());
            for (int i = 1; i < pts.size(); ++i)
                linePath.lineTo(pts[i]);

            if (s == 0 && pts.size() >= 2) {
                QPainterPath fillPath = linePath;
                fillPath.lineTo(pts.last().x(), baseY);
                fillPath.lineTo(pts.first().x(), baseY);
                fillPath.closeSubpath();
                QLinearGradient grad(0, plotArea.top(), 0, baseY);
                QColor cTop = col;
                cTop.setAlpha(72);
                QColor cBot = col;
                cBot.setAlpha(6);
                grad.setColorAt(0.0, cTop);
                grad.setColorAt(1.0, cBot);
                p.fillPath(fillPath, grad);
            }

            p.setPen(QPen(col, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(linePath);

            for (int i = 0; i < pts.size(); ++i) {
                p.setBrush(theme::kPanel);
                p.setPen(QPen(col, 2));
                p.drawEllipse(pts[i], 3.8, 3.8);
                m_hits.push_back({QRectF(pts[i].x() - 10, pts[i].y() - 10, 20, 20),
                                  QStringLiteral("%1 • %2: %3")
                                      .arg(m_data.categories[i], ser.name,
                                           formatPlainNumber(ser.values[i], 2))});
            }
        }
    }

    // Legend
    int lx = legendRect.left();
    for (int s = 0; s < nSer; ++s) {
        const QColor col = m_data.series[s].color.isValid() ? m_data.series[s].color : pal[s % pal.size()];
        p.fillRect(lx, legendRect.top() + 9, 10, 8, col);
        p.setPen(theme::kMuted);
        const int tw = p.fontMetrics().horizontalAdvance(m_data.series[s].name);
        p.drawText(lx + 14, legendRect.top(), tw + 6, legendH, Qt::AlignVCenter | Qt::AlignLeft,
                   m_data.series[s].name);
        lx += tw + 26;
    }
}

ChartWidget::ChartWidget(QWidget *parent) : QWidget(parent) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(6);
    m_titleEdit = new QLineEdit(this);
    m_titleEdit->setPlaceholderText(trs("chart.title_placeholder"));
    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(trs("chart.type_bar"), static_cast<int>(ChartType::Bar));
    m_typeCombo->addItem(trs("chart.type_line"), static_cast<int>(ChartType::Line));
    m_typeCombo->addItem(trs("chart.type_pie"), static_cast<int>(ChartType::Pie));
    m_typeCombo->setMinimumWidth(88);
    topRow->addWidget(m_titleEdit, 1);
    topRow->addWidget(m_typeCombo);
    root->addLayout(topRow);

    m_canvas = new ChartCanvas(this);
    root->addWidget(m_canvas, 1);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(6);
    m_refreshBtn = new QPushButton(trs("chart.update"), this);
    m_exportBtn = new QPushButton(trs("chart.export_png"), this);
    m_exportBtn->setObjectName(QStringLiteral("accentBtn"));
    btnRow->addWidget(m_refreshBtn);
    btnRow->addStretch();
    btnRow->addWidget(m_exportBtn);
    root->addLayout(btnRow);

    connect(m_titleEdit, &QLineEdit::textChanged, this, [this](const QString &t) {
        m_canvas->setChartTitle(t);
    });
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        m_canvas->setChartType(static_cast<ChartType>(m_typeCombo->itemData(idx).toInt()));
    });
    connect(m_refreshBtn, &QPushButton::clicked, this, &ChartWidget::refreshRequested);
    connect(m_exportBtn, &QPushButton::clicked, this, [this]() {
        const QString out = QFileDialog::getSaveFileName(
            this, trs("dlg.png_title"), QStringLiteral("grafic.png"), QStringLiteral("PNG (*.png)"));
        if (out.isEmpty())
            return;
        const QPixmap pm = m_canvas->renderToPixmap(QSize(1200, 700));
        if (pm.save(out, "PNG"))
            emit statusMessage(trs("chart.saved_png").arg(out));
    });
}

void ChartWidget::retranslate() {
    m_titleEdit->setPlaceholderText(trs("chart.title_placeholder"));
    const int cur = m_typeCombo->currentIndex();
    m_typeCombo->blockSignals(true);
    m_typeCombo->setItemText(0, trs("chart.type_bar"));
    m_typeCombo->setItemText(1, trs("chart.type_line"));
    m_typeCombo->setItemText(2, trs("chart.type_pie"));
    m_typeCombo->setCurrentIndex(cur);
    m_typeCombo->blockSignals(false);
    m_refreshBtn->setText(trs("chart.update"));
    m_exportBtn->setText(trs("chart.export_png"));
    m_canvas->update();
}

void ChartWidget::setChartType(ChartType t) {
    m_typeCombo->setCurrentIndex(static_cast<int>(t));
    m_canvas->setChartType(t);
}

QPixmap ChartWidget::renderToPixmap(const QSize &size) const {
    return m_canvas->renderToPixmap(size);
}

ChartDataset ChartWidget::extractDataset(const Workbook &wb, int sheetIdx, const CellRange &range) {
    ChartDataset ds;
    if (sheetIdx < 0 || sheetIdx >= wb.sheetCount())
        return ds;
    const Sheet &sh = wb.sheet(sheetIdx);
    const auto &pal = paletteColors();

    int r0 = range.top;
    int r1 = std::min(range.bottom, sh.rowCount - 1);
    int c0 = range.left;
    int c1 = std::min(range.right, sh.colCount - 1);

    if (r1 < r0 || c1 < c0)
        return ds;

    // Detect if top row is headers (mostly strings, non-numeric)
    bool firstRowIsHeader = false;
    if (r1 > r0) {
        int strCount = 0, numCount = 0;
        for (int c = c0; c <= c1; ++c) {
            if (const CellData *cd = sh.findCell(r0, c)) {
                if (std::holds_alternative<double>(cd->computed)) ++numCount;
                else if (std::holds_alternative<QString>(cd->computed) && !cd->rawInput.isEmpty()) ++strCount;
            }
        }
        firstRowIsHeader = (strCount > 0 && numCount == 0);
    }

    int dataR0 = firstRowIsHeader ? r0 + 1 : r0;

    // Detect if first column contains labels
    int labelCol = -1;
    if (c1 > c0) {
        int textRows = 0;
        for (int r = dataR0; r <= r1; ++r) {
            if (const CellData *cd = sh.findCell(r, c0)) {
                if (std::holds_alternative<QString>(cd->computed) && !cd->rawInput.isEmpty())
                    ++textRows;
            }
        }
        if (textRows >= std::max(1, (r1 - dataR0 + 1) / 2))
            labelCol = c0;
    }

    // Categories
    for (int r = dataR0; r <= r1; ++r) {
        // Skip empty trailing rows
        bool anyVal = false;
        for (int c = c0; c <= c1; ++c) {
            if (const CellData *cd = sh.findCell(r, c); cd && !cd->rawInput.isEmpty()) {
                anyVal = true;
                break;
            }
        }
        if (!anyVal)
            continue;
        if (labelCol >= 0) {
            const CellData *lc = sh.findCell(r, labelCol);
            QString lbl = lc ? formatCellValue(lc->computed, CellStyle{}) : QString::number(r + 1);
            // Skip GRAND TOTAL rows so chart stays balanced
            if (lbl.trimmed().startsWith(QStringLiteral("TOTAL"), Qt::CaseInsensitive))
                continue;
            ds.categories.push_back(lbl);
        } else {
            ds.categories.push_back(QString::number(r + 1));
        }
    }

    const int firstDataCol = (labelCol >= 0) ? c0 + 1 : c0;
    int serColorIdx = 0;
    for (int c = firstDataCol; c <= c1; ++c) {
        ChartSeries ser;
        if (firstRowIsHeader) {
            const CellData *hc = sh.findCell(r0, c);
            ser.name = hc ? formatCellValue(hc->computed, CellStyle{}) : colToLetters(c);
        } else {
            ser.name = colToLetters(c);
        }
        int numericCount = 0;
        for (int r = dataR0; r <= r1; ++r) {
            if (labelCol >= 0) {
                const CellData *lc = sh.findCell(r, labelCol);
                const QString lbl = lc ? formatCellValue(lc->computed, CellStyle{}) : QString();
                if (lbl.trimmed().startsWith(QStringLiteral("TOTAL"), Qt::CaseInsensitive))
                    continue;
            }
            bool anyVal = false;
            for (int cc = c0; cc <= c1; ++cc) {
                if (const CellData *cd = sh.findCell(r, cc); cd && !cd->rawInput.isEmpty()) {
                    anyVal = true;
                    break;
                }
            }
            if (!anyVal)
                continue;
            const CellData *cd = sh.findCell(r, c);
            if (cd) {
                if (const auto *d = std::get_if<double>(&cd->computed)) {
                    ser.values.push_back(*d);
                    ++numericCount;
                } else {
                    ser.values.push_back(0.0);
                }
            } else {
                ser.values.push_back(0.0);
            }
        }
        if (numericCount > 0 && !ser.values.isEmpty()) {
            ser.color = pal[serColorIdx % pal.size()];
            ++serColorIdx;
            ds.series.push_back(std::move(ser));
        }
    }
    return ds;
}

void ChartWidget::updateFromRange(const Workbook &wb, int sheetIdx, const CellRange &range) {
    ChartDataset ds = extractDataset(wb, sheetIdx, range);
    if (!m_titleEdit->text().trimmed().isEmpty())
        ds.title = m_titleEdit->text().trimmed();
    else
        ds.title = wb.sheet(sheetIdx).name;
    m_canvas->setDataset(ds);
}

void ChartWidget::updateAuto(const Workbook &wb, int sheetIdx) {
    if (sheetIdx < 0 || sheetIdx >= wb.sheetCount())
        return;
    const Sheet &sh = wb.sheet(sheetIdx);
    const int maxR = std::min(sh.maxUsedRow(), 30);
    const int maxC = std::min(sh.maxUsedCol(), 10);
    if (maxR < 1 || maxC < 1) {
        m_canvas->setDataset(ChartDataset{});
        return;
    }
    // Find best header row (first row with >= 2 filled cells)
    int hdrRow = 0;
    for (int r = 0; r <= std::min(3, maxR); ++r) {
        int filled = 0;
        for (int c = 0; c <= maxC; ++c) {
            if (const CellData *cd = sh.findCell(r, c); cd && !cd->rawInput.isEmpty())
                ++filled;
        }
        if (filled >= 2) {
            hdrRow = r;
            break;
        }
    }
    // Stop before blank line or summary block
    int endRow = hdrRow;
    for (int r = hdrRow + 1; r <= maxR; ++r) {
        const CellData *first = sh.findCell(r, 0);
        if (!first || first->rawInput.isEmpty())
            break;
        if (first->rawInput.trimmed().startsWith(QStringLiteral("TOTAL"), Qt::CaseInsensitive))
            break;
        endRow = r;
    }
    updateFromRange(wb, sheetIdx, CellRange{hdrRow, 0, endRow, std::min(maxC, 2)});
}

} // namespace omagrid
