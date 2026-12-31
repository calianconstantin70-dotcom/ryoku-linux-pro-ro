#pragma once

#include <QColor>
#include <QWidget>

namespace omamotion {

/**
 * Slider profesional desenat la pixel (QPainter) în stilul OmaTools Dark Studio.
 * - Linie hairline de 2px cu progres colorat accent + thumb subtil cu glow la hover
 * - Etichetă la stânga și valoare numerică tabulară la dreapta
 * - Dublu-click resetează la valoarea implicită
 * - Semnale dragStarted() / valueChanged() / valueCommitted() pentru Undo curat
 */
class StudioSlider : public QWidget {
    Q_OBJECT
public:
    explicit StudioSlider(const QString &label, double minVal, double maxVal,
                          double defaultVal, double step = 1.0, int decimals = 1,
                          const QString &suffix = {}, QWidget *parent = nullptr);

    double value() const { return m_value; }
    void setValue(double v, bool emitSignal = false);
    void setLabel(const QString &label);
    void setAccentColor(const QColor &c);
    void setDefaultValue(double v) { m_defaultVal = v; }
    void setRange(double minVal, double maxVal);
    void setSuffix(const QString &s);

signals:
    void dragStarted();
    void valueChanged(double v);
    void valueCommitted(double v);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QRectF trackRect() const;
    double posToValue(double x) const;
    void applyValue(double v, bool commit);

    QString m_label;
    QString m_suffix;
    double m_min = 0.0;
    double m_max = 100.0;
    double m_value = 0.0;
    double m_defaultVal = 0.0;
    double m_step = 1.0;
    int m_decimals = 1;
    QColor m_accent{QStringLiteral("#22c55e")};
    bool m_hovered = false;
    bool m_dragging = false;
};

} // namespace omamotion
