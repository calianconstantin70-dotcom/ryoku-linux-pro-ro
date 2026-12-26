#include "theme.hpp"

namespace omagrid::theme {

QString buildStyleSheet() {
    return QStringLiteral(R"QSS(
* {
    font-family: "Inter", "Cantarell", "Noto Sans", "DejaVu Sans", sans-serif;
    font-size: 12px;
    color: #E6ECF5;
    outline: none;
}

QMainWindow, QDialog {
    background-color: #0B0E13;
}

QWidget#topBar {
    background-color: #11161E;
    border-bottom: 1px solid #222B38;
}

QWidget#formatBar {
    background-color: #11161E;
    border-bottom: 1px solid #222B38;
}

QWidget#formulaBar {
    background-color: #0E131B;
    border-bottom: 1px solid #222B38;
}

QWidget#findBar {
    background-color: #161C26;
    border-bottom: 1px solid #222B38;
}

QWidget#sheetBar {
    background-color: #11161E;
    border-top: 1px solid #222B38;
}

QLabel#appBadge {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 5px;
    padding: 2px 8px;
    color: #E6ECF5;
    font-weight: 700;
    font-size: 12px;
    letter-spacing: 0.3px;
}

QLabel#fxBadge {
    color: #4F8CFF;
    font-weight: 700;
    font-style: italic;
    font-size: 13px;
    padding: 0 6px;
}

QLabel#mutedLabel {
    color: #8B97A8;
    font-size: 11px;
}

QToolButton, QPushButton {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 4px;
    padding: 3px 7px;
    color: #E6ECF5;
    min-height: 20px;
}

QToolButton:hover, QPushButton:hover {
    background-color: #161C26;
    border-color: #222B38;
}

QToolButton:pressed, QPushButton:pressed {
    background-color: #1E2633;
}

QToolButton:checked, QPushButton:checked {
    background-color: rgba(79, 140, 255, 0.20);
    border-color: #4F8CFF;
    color: #93C5FD;
}

QToolButton#accentBtn, QPushButton#accentBtn {
    background-color: #4F8CFF;
    border: 1px solid #4F8CFF;
    color: #0B0E13;
    font-weight: 600;
}

QToolButton#accentBtn:hover, QPushButton#accentBtn:hover {
    background-color: #60A5FA;
    border-color: #60A5FA;
}

QPushButton#langToggle {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 4px;
    padding: 2px 8px;
    font-weight: 700;
    font-size: 11px;
    color: #4F8CFF;
    min-width: 52px;
}

QPushButton#langToggle:hover {
    border-color: #4F8CFF;
    background-color: #1C2533;
}

QToolButton#sheetTab {
    background-color: transparent;
    border: none;
    border-right: 1px solid #222B38;
    border-top: 2px solid transparent;
    border-radius: 0px;
    padding: 4px 12px;
    color: #8B97A8;
    font-size: 11px;
    font-weight: 500;
}

QToolButton#sheetTab:hover {
    background-color: #161C26;
    color: #E6ECF5;
}

QToolButton#sheetTab:checked {
    background-color: #0B0E13;
    border-top: 2px solid #4F8CFF;
    color: #E6ECF5;
    font-weight: 600;
}

QLineEdit, QPlainTextEdit, QTextEdit, QTextBrowser {
    background-color: #0B0E13;
    border: 1px solid #222B38;
    border-radius: 4px;
    padding: 3px 6px;
    color: #E6ECF5;
    selection-background-color: #4F8CFF;
    selection-color: #0B0E13;
}

QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus {
    border-color: #4F8CFF;
}

QLineEdit#cellAddr {
    background-color: #161C26;
    border: 1px solid #222B38;
    font-weight: 700;
    color: #E6ECF5;
    padding: 2px 6px;
    min-width: 62px;
    max-width: 78px;
}

QLineEdit#formulaEdit {
    background-color: #0B0E13;
    border: 1px solid #222B38;
    font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace;
    font-size: 12px;
    padding: 2px 8px;
}

QComboBox, QSpinBox {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 4px;
    padding: 2px 6px;
    color: #E6ECF5;
    min-height: 22px;
}

QComboBox:hover, QSpinBox:hover {
    border-color: #36455A;
}

QComboBox::drop-down {
    border: none;
    width: 16px;
}

QComboBox QAbstractItemView {
    background-color: #161C26;
    border: 1px solid #222B38;
    color: #E6ECF5;
    selection-background-color: #4F8CFF;
    selection-color: #0B0E13;
}

QMenu {
    background-color: #161C26;
    border: 1px solid #222B38;
    padding: 4px;
}

QMenu::item {
    padding: 5px 18px 5px 10px;
    border-radius: 3px;
}

QMenu::item:selected {
    background-color: #4F8CFF;
    color: #0B0E13;
}

QMenu::separator {
    height: 1px;
    background: #222B38;
    margin: 4px 6px;
}

QTableView {
    background-color: #0B0E13;
    alternate-background-color: #0D1117;
    gridline-color: #1C2330;
    border: none;
    color: #E6ECF5;
    selection-background-color: rgba(79, 140, 255, 0.22);
    selection-color: #E6ECF5;
}

QTableView::item:focus {
    background-color: rgba(79, 140, 255, 0.26);
}

QTableCornerButton::section {
    background-color: #11161E;
    border: none;
    border-right: 1px solid #222B38;
    border-bottom: 1px solid #222B38;
}

QHeaderView::section {
    background-color: #11161E;
    color: #8B97A8;
    border: none;
    border-right: 1px solid #222B38;
    border-bottom: 1px solid #222B38;
    padding: 3px 4px;
    font-size: 11px;
    font-weight: 600;
}

QHeaderView::section:checked {
    background-color: #182336;
    color: #4F8CFF;
}

QSplitter::handle {
    background-color: #222B38;
    width: 1px;
    height: 1px;
}

QTabWidget#studioPanel::pane {
    background-color: #11161E;
    border: none;
    border-left: 1px solid #222B38;
}

QTabWidget#studioPanel > QTabBar::tab {
    background-color: #11161E;
    color: #8B97A8;
    border: none;
    border-bottom: 2px solid transparent;
    border-left: 1px solid #222B38;
    padding: 6px 14px;
    font-weight: 600;
    font-size: 11px;
}

QTabWidget#studioPanel > QTabBar::tab:selected {
    color: #E6ECF5;
    background-color: #161C26;
    border-bottom-color: #4F8CFF;
}

QStatusBar {
    background-color: #11161E;
    border-top: 1px solid #222B38;
    color: #8B97A8;
    font-size: 11px;
}

QStatusBar::item {
    border: none;
}

QScrollBar:vertical {
    background: #0B0E13;
    width: 10px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #222B38;
    min-height: 24px;
    border-radius: 5px;
    margin: 2px;
}

QScrollBar::handle:vertical:hover {
    background: #36455A;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}

QScrollBar:horizontal {
    background: #0B0E13;
    height: 10px;
    margin: 0;
}

QScrollBar::handle:horizontal {
    background: #222B38;
    min-width: 24px;
    border-radius: 5px;
    margin: 2px;
}

QScrollBar::handle:horizontal:hover {
    background: #36455A;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0;
}

QToolTip {
    background-color: #161C26;
    color: #E6ECF5;
    border: 1px solid #4F8CFF;
    padding: 4px 8px;
    font-size: 11px;
}

QFrame#vSep {
    background-color: #222B38;
    max-width: 1px;
    min-width: 1px;
    margin: 4px 3px;
}

QFrame#card {
    background-color: #161C26;
    border: 1px solid #222B38;
    border-radius: 6px;
}
)QSS");
}

} // namespace omagrid::theme
