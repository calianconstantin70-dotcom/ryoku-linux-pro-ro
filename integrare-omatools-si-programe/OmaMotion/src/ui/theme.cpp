#include "theme.hpp"

#include <QColor>

namespace omamotion {

QString omaMotionStyleSheet(const QString &accentHex, const QString &accentFg) {
    const QColor ac = QColor::fromString(accentHex).isValid()
                          ? QColor::fromString(accentHex)
                          : QColor(QStringLiteral("#22c55e"));
    const QString ac14 = QStringLiteral("rgba(%1, %2, %3, 0.14)").arg(ac.red()).arg(ac.green()).arg(ac.blue());
    const QString ac22 = QStringLiteral("rgba(%1, %2, %3, 0.22)").arg(ac.red()).arg(ac.green()).arg(ac.blue());

    QString qss = QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Noto Sans", sans-serif;
    font-size: 12px;
    color: #E7EDF7;
}
QMainWindow, QDialog {
    background-color: #0B0E13;
}
QSplitter::handle {
    background-color: #202836;
}
QSplitter::handle:horizontal { width: 2px; }
QSplitter::handle:vertical { height: 2px; }
QWidget#topStudioBar {
    background-color: #111216;
    border-bottom: 1px solid #293241;
    min-height: 36px;
    max-height: 36px;
}
QWidget#leftToolRail {
    background-color: #111216;
    border-right: 1px solid #293241;
    min-width: 44px;
    max-width: 44px;
}
QWidget#panelSurface {
    background-color: #111722;
}
QWidget#cardSurface {
    background-color: #171E2A;
    border: 1px solid #293241;
    border-radius: 5px;
}
QWidget#timelineToolbar {
    background-color: #111216;
    border-top: 1px solid #293241;
    border-bottom: 1px solid #293241;
    min-height: 34px;
    max-height: 34px;
}
QMenuBar#inlineMenuBar {
    background: transparent;
    border: none;
    padding: 0px;
}
QMenuBar#inlineMenuBar::item {
    background: transparent;
    padding: 4px 8px;
    margin: 2px 1px;
    border-radius: 3px;
    color: #A7B1C1;
}
QMenuBar#inlineMenuBar::item:selected,
QMenuBar#inlineMenuBar::item:pressed {
    background-color: #1B2431;
    color: #E7EDF7;
}
QMenu {
    background-color: #181A20;
    border: 1px solid #293241;
    border-radius: 5px;
    padding: 4px;
}
QMenu::item {
    padding: 5px 22px 5px 10px;
    border-radius: 3px;
    color: #E7EDF7;
}
QMenu::item:selected {
    background-color: #1B2431;
    color: #FFFFFF;
}
QMenu::item:disabled {
    color: #556072;
}
QMenu::separator {
    height: 1px;
    background-color: #293241;
    margin: 4px 6px;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 4px;
    padding: 4px;
    color: #A7B1C1;
    font-weight: 600;
}
QToolButton:hover {
    background-color: #1B2431;
    border-color: #293241;
    color: #E7EDF7;
}
QToolButton:checked {
    background-color: @ACCENT_14@;
    border: 1px solid @ACCENT@;
    color: @ACCENT@;
}
QToolButton:disabled {
    opacity: 0.4;
    color: #475569;
}
QPushButton {
    background-color: #181E29;
    border: 1px solid #293241;
    border-radius: 4px;
    padding: 4px 10px;
    color: #E7EDF7;
    font-weight: 500;
    min-height: 22px;
}
QPushButton:hover {
    background-color: #222D3D;
    border-color: #3A4658;
}
QPushButton:pressed {
    background-color: #141A24;
}
QPushButton:disabled {
    color: #556072;
    background-color: #141A24;
}
QPushButton#accentGreen {
    background-color: @ACCENT@;
    border: 1px solid @ACCENT@;
    color: @ACCENT_FG@;
    font-weight: 700;
}
QPushButton#accentGreen:hover {
    border-color: #E7EDF7;
}
QPushButton#accentAi {
    background-color: #8B5CF6;
    border: 1px solid #A78BFA;
    color: #F5F3FF;
    font-weight: 700;
}
QPushButton#accentAi:hover {
    background-color: #7C3AED;
}
QPushButton#flatPill {
    background: transparent;
    border: 1px solid #293241;
    border-radius: 4px;
    color: #A7B1C1;
    padding: 2px 8px;
    min-height: 20px;
    font-size: 11px;
    font-weight: 600;
}
QPushButton#flatPill:hover {
    background-color: #1B2431;
    color: #E7EDF7;
}
QPushButton#flatPill:checked {
    background-color: @ACCENT_22@;
    border-color: @ACCENT@;
    color: @ACCENT@;
}
QTabWidget::pane {
    border: none;
    background-color: #111722;
}
QTabBar {
    background-color: #181A20;
    border-bottom: 1px solid #293241;
}
QTabBar::tab {
    background-color: #181A20;
    color: #7D8A9E;
    padding: 7px 12px;
    border-right: 1px solid #202836;
    border-bottom: 2px solid transparent;
    font-size: 11px;
    font-weight: 600;
}
QTabBar::tab:hover { color: #CBD5E1; }
QTabBar::tab:selected {
    background-color: #111722;
    color: #E7EDF7;
    border-bottom: 2px solid @ACCENT@;
}
QGroupBox {
    background-color: #171E2A;
    border: 1px solid #293241;
    border-radius: 5px;
    margin-top: 8px;
    padding: 6px 6px 5px 6px;
    font-size: 10px;
    font-weight: 700;
    color: #A7B1C1;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 8px;
    padding: 0 5px;
    color: #A7B1C1;
}
QLineEdit, QPlainTextEdit, QTextEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    background-color: #0B0E13;
    border: 1px solid #293241;
    border-radius: 4px;
    padding: 3px 6px;
    color: #E7EDF7;
    selection-background-color: @ACCENT_22@;
}
QLineEdit:focus, QPlainTextEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus {
    border-color: @ACCENT@;
}
QComboBox::drop-down {
    border: none;
    width: 18px;
}
QProgressBar {
    background-color: #0B0E13;
    border: 1px solid #293241;
    border-radius: 4px;
    text-align: center;
    font-size: 11px;
    color: #E7EDF7;
}
QProgressBar::chunk {
    background-color: @ACCENT@;
    border-radius: 3px;
}
QStatusBar {
    background-color: #111216;
    border-top: 1px solid #293241;
    color: #7D8A9E;
    min-height: 24px;
    max-height: 24px;
}
QStatusBar QLabel {
    color: #A7B1C1;
    font-size: 11px;
}
QPushButton#compPill {
    background-color: #1B2431;
    border: 1px solid #3A4658;
    border-radius: 4px;
    color: #E7EDF7;
    padding: 2px 9px;
    min-height: 20px;
    font-size: 11px;
    font-weight: 600;
}
QPushButton#compPill:hover {
    background-color: #263345;
    border-color: @ACCENT@;
}
QScrollArea {
    background-color: #111722;
    border: none;
}
QScrollBar:vertical, QScrollBar:horizontal {
    background: #0B0E13;
    width: 7px;
    height: 7px;
}
QScrollBar::handle {
    background: #475569;
    border-radius: 3px;
    min-height: 24px;
}
QScrollBar::handle:hover {
    background: #64748B;
}
QScrollBar::add-line, QScrollBar::sub-line {
    height: 0px;
    width: 0px;
}
QCheckBox {
    color: #CBD5E1;
    spacing: 6px;
    font-size: 11px;
}
QCheckBox::indicator {
    width: 14px;
    height: 14px;
    border: 1px solid #3A4658;
    border-radius: 3px;
    background: #0B0E13;
}
QCheckBox::indicator:checked {
    background: @ACCENT@;
    border-color: @ACCENT@;
}
QToolTip {
    background-color: #181A20;
    color: #E7EDF7;
    border: 1px solid #293241;
    padding: 4px 6px;
    font-size: 11px;
}
)QSS");
    qss.replace(QStringLiteral("@ACCENT@"), ac.name());
    qss.replace(QStringLiteral("@ACCENT_FG@"), accentFg);
    qss.replace(QStringLiteral("@ACCENT_14@"), ac14);
    qss.replace(QStringLiteral("@ACCENT_22@"), ac22);
    return qss;
}

} // namespace omamotion
