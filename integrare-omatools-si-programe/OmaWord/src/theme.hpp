#pragma once

#include <QString>

namespace omaword {

inline QString omaWordStyleSheet() {
    return QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Noto Sans", "Segoe UI", sans-serif;
    font-size: 12px;
    color: #E6ECF5;
}
QMainWindow, QDialog {
    background-color: #0B0E13;
}
QWidget#topStudioBar {
    background-color: #11161E;
    border-bottom: 1px solid #222B38;
    min-height: 32px;
    max-height: 32px;
}
QWidget#formatToolbar {
    background-color: #11161E;
    border-bottom: 1px solid #222B38;
}
QWidget#findBar {
    background-color: #161C26;
    border-bottom: 1px solid #222B38;
}
QWidget#outlinePanel {
    background-color: #11161E;
    border-right: 1px solid #222B38;
}
QWidget#aiStudioPanel {
    background-color: #11161E;
    border-left: 1px solid #222B38;
}
QWidget#statusStrip {
    background-color: #11161E;
    border-top: 1px solid #222B38;
    min-height: 24px;
    max-height: 24px;
}
QWidget#canvasSurround {
    background-color: #0B0E13;
}
QLabel#appBadge {
    color: #E6ECF5;
    font-size: 12px;
    font-weight: 700;
    letter-spacing: 0.3px;
}
QLabel#panelTitle {
    color: #E6ECF5;
    font-size: 11px;
    font-weight: 700;
    letter-spacing: 0.4px;
    text-transform: uppercase;
}
QLabel#mutedLabel {
    color: #8B97A8;
    font-size: 11px;
}
QLabel#statusPill {
    color: #8B97A8;
    font-size: 11px;
    padding: 0 6px;
}
QLabel#offlineBadge {
    background-color: rgba(34, 197, 94, 0.14);
    border: 1px solid rgba(34, 197, 94, 0.45);
    border-radius: 3px;
    color: #22C55E;
    font-size: 10px;
    font-weight: 600;
    padding: 2px 6px;
}
QLabel#warnBadge {
    background-color: rgba(245, 158, 11, 0.14);
    border: 1px solid rgba(245, 158, 11, 0.45);
    border-radius: 3px;
    color: #F59E0B;
    font-size: 10px;
    font-weight: 600;
    padding: 2px 6px;
}
QFrame#vSep {
    background-color: #222B38;
    min-width: 1px;
    max-width: 1px;
    margin: 5px 2px;
}
QFrame#hSep {
    background-color: #222B38;
    min-height: 1px;
    max-height: 1px;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 3px;
    padding: 2px 5px;
    color: #C5CFDD;
    min-height: 22px;
}
QToolButton:hover {
    background-color: #161C26;
    border-color: #222B38;
    color: #E6ECF5;
}
QToolButton:checked {
    background-color: rgba(79, 140, 255, 0.18);
    border: 1px solid #4F8CFF;
    color: #E6ECF5;
}
QToolButton:pressed {
    background-color: #1E2736;
}
QPushButton {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 3px;
    padding: 4px 10px;
    color: #E6ECF5;
    font-weight: 500;
    min-height: 22px;
}
QPushButton:hover {
    background-color: #1D2533;
    border-color: #313E52;
}
QPushButton:pressed {
    background-color: #242E40;
}
QPushButton#accentBtn {
    background-color: #4F8CFF;
    border: 1px solid #4F8CFF;
    color: #0B0E13;
    font-weight: 600;
}
QPushButton#accentBtn:hover {
    background-color: #669BFF;
    border-color: #669BFF;
}
QPushButton#langBtn {
    background-color: #161C26;
    border: 1px solid #4F8CFF;
    border-radius: 3px;
    color: #E6ECF5;
    font-size: 11px;
    font-weight: 700;
    padding: 1px 8px;
    min-height: 20px;
    max-height: 22px;
}
QPushButton#langBtn:hover {
    background-color: rgba(79, 140, 255, 0.20);
}
QPushButton#aiActionCard {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 4px;
    padding: 8px 10px;
    text-align: left;
    color: #E6ECF5;
    font-weight: 600;
    min-height: 34px;
}
QPushButton#aiActionCard:hover {
    background-color: #1B2330;
    border-color: #4F8CFF;
}
QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 3px;
    padding: 2px 6px;
    color: #E6ECF5;
    min-height: 22px;
    selection-background-color: #4F8CFF;
    selection-color: #0B0E13;
}
QComboBox:hover, QSpinBox:hover, QDoubleSpinBox:hover, QLineEdit:hover {
    border-color: #324055;
}
QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus {
    border-color: #4F8CFF;
}
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: top right;
    width: 18px;
    border: none;
}
QComboBox::down-arrow {
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid #8B97A8;
    margin-right: 5px;
}
QComboBox::down-arrow:hover {
    border-top-color: #E6ECF5;
}
QComboBox QAbstractItemView {
    background-color: #161C26;
    border: 1px solid #222B38;
    color: #E6ECF5;
    selection-background-color: rgba(79, 140, 255, 0.25);
    selection-color: #FFFFFF;
}
QTreeWidget {
    background-color: transparent;
    border: none;
    outline: none;
    padding: 4px;
    color: #C5CFDD;
}
QTreeWidget::item {
    padding: 4px 6px;
    border-radius: 3px;
    min-height: 22px;
}
QTreeWidget::item:hover {
    background-color: #161C26;
    color: #E6ECF5;
}
QTreeWidget::item:selected {
    background-color: rgba(79, 140, 255, 0.18);
    border: 1px solid rgba(79, 140, 255, 0.45);
    color: #FFFFFF;
}
QTextEdit#plainBox, QPlainTextEdit#plainBox {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 4px;
    color: #E6ECF5;
    padding: 6px;
}
QMenu {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 4px;
    padding: 4px;
}
QMenu::item {
    padding: 5px 20px 5px 10px;
    border-radius: 3px;
    color: #E6ECF5;
}
QMenu::item:selected {
    background-color: rgba(79, 140, 255, 0.22);
    color: #FFFFFF;
}
QMenu::separator {
    height: 1px;
    background-color: #222B38;
    margin: 4px 6px;
}
QScrollArea {
    background-color: #0B0E13;
    border: none;
}
QScrollBar:vertical {
    background: #0B0E13;
    width: 9px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #222B38;
    border-radius: 4px;
    min-height: 30px;
    margin: 2px;
}
QScrollBar::handle:vertical:hover {
    background: #334157;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: none;
    height: 0;
}
QScrollBar:horizontal {
    background: #0B0E13;
    height: 9px;
    margin: 0;
}
QScrollBar::handle:horizontal {
    background: #222B38;
    border-radius: 4px;
    min-width: 30px;
    margin: 2px;
}
QScrollBar::handle:horizontal:hover {
    background: #334157;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: none;
    width: 0;
}
QCheckBox {
    spacing: 6px;
    color: #E6ECF5;
}
QCheckBox::indicator {
    width: 14px;
    height: 14px;
    border-radius: 3px;
    border: 1px solid #222B38;
    background: #161C26;
}
QCheckBox::indicator:checked {
    background: #4F8CFF;
    border-color: #4F8CFF;
}
QGroupBox {
    border: 1px solid #222B38;
    border-radius: 4px;
    margin-top: 8px;
    padding: 8px;
    color: #8B97A8;
    font-weight: 600;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 8px;
    padding: 0 4px;
}
QSplitter::handle {
    background-color: #222B38;
    width: 1px;
    height: 1px;
}
QToolTip {
    background-color: #161C26;
    border: 1px solid #4F8CFF;
    color: #E6ECF5;
    padding: 4px 7px;
    border-radius: 3px;
}
QDialog QLabel {
    color: #E6ECF5;
}
)QSS");
}

} // namespace omaword
