/*
    LANShare - LAN file transfer.
    Copyright (C) 2016 Abdul Aris R. <abdularisrahmanudin10@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "theme.h"

#include <QGuiApplication>
#include <QPalette>
#include <QColor>
#include <QMap>

bool Theme::isDark()
{
    const QColor win = QGuiApplication::palette().color(QPalette::Window);
    return win.lightness() < 128;
}

static QString buildStyleSheet(bool dark)
{
    QMap<QString, QString> c;
    if (!dark) {
        c["@WIN@"]           = "#F3F5F7";
        c["@BASE@"]          = "#FFFFFF";
        c["@ALT@"]           = "#F7F9FB";
        c["@INPUT_BG@"]      = "#FFFFFF";
        c["@HEADER_BG@"]     = "#FBFCFD";
        c["@MENU_BG@"]       = "#FFFFFF";
        c["@TEXT@"]          = "#1F2933";
        c["@TEXT_DIM@"]      = "#6B7785";
        c["@BORDER@"]        = "#E3E8EE";
        c["@ACCENT@"]        = "#2F6FED";
        c["@ACCENT_HOVER@"]  = "#255FCC";
        c["@ACCENT_TEXT@"]   = "#FFFFFF";
        c["@HOVER@"]         = "#EEF3FC";
        c["@SELECTED@"]      = "#DCE7FB";
        c["@SELECTED_TEXT@"] = "#17324F";
        c["@TOOLTIP_BG@"]    = "#1F2933";
        c["@TOOLTIP_TEXT@"]  = "#F3F5F7";
        c["@SCROLL@"]        = "#C4CDD6";
        c["@SUCCESS@"]       = "#15803D";
        c["@SUCCESS_BG@"]    = "#E7F6EC";
        c["@ERROR@"]         = "#B91C1C";
        c["@ERROR_BG@"]      = "#FDECEC";
    } else {
        c["@WIN@"]           = "#14171C";
        c["@BASE@"]          = "#1D2129";
        c["@ALT@"]           = "#242A34";
        c["@INPUT_BG@"]      = "#171B22";
        c["@HEADER_BG@"]     = "#222834";
        c["@MENU_BG@"]       = "#232935";
        c["@TEXT@"]          = "#E6E9EE";
        c["@TEXT_DIM@"]      = "#9AA4B2";
        c["@BORDER@"]        = "#323A46";
        c["@ACCENT@"]        = "#4C8DFF";
        c["@ACCENT_HOVER@"]  = "#3B78E0";
        c["@ACCENT_TEXT@"]   = "#FFFFFF";
        c["@HOVER@"]         = "#2A323F";
        c["@SELECTED@"]      = "#23405F";
        c["@SELECTED_TEXT@"] = "#DCE7FB";
        c["@TOOLTIP_BG@"]    = "#0E1116";
        c["@TOOLTIP_TEXT@"]  = "#E6E9EE";
        c["@SCROLL@"]        = "#3A4351";
        c["@SUCCESS@"]       = "#4ADE80";
        c["@SUCCESS_BG@"]    = "#17351F";
        c["@ERROR@"]         = "#F87171";
        c["@ERROR_BG@"]      = "#3B1D1D";
    }

    QString qss = R"QSS(
QMainWindow, QDialog {
    background-color: @WIN@;
}

QFrame#appHeader {
    background-color: @BASE@;
    border: 1px solid @BORDER@;
    border-radius: 12px;
}

QWidget[card="true"] {
    background-color: @BASE@;
    border: 1px solid @BORDER@;
    border-radius: 12px;
}

QWidget {
    color: @TEXT@;
}

QToolBar {
    background-color: @BASE@;
    border: none;
    border-bottom: 1px solid @BORDER@;
    padding: 6px 10px;
    spacing: 4px;
}

QToolBar::separator {
    background: @BORDER@;
    width: 1px;
    margin: 4px 8px;
}

QToolButton {
    background-color: transparent;
    border: none;
    border-radius: 6px;
    padding: 6px 12px;
    margin: 0 2px;
    color: @TEXT@;
}

QToolButton:hover {
    background-color: @HOVER@;
}

QToolButton:pressed, QToolButton:checked {
    background-color: @SELECTED@;
    color: @ACCENT@;
}

QToolButton[primary="true"] {
    background-color: @ACCENT@;
    color: @ACCENT_TEXT@;
    border: none;
    border-radius: 8px;
    padding: 9px 16px;
    font-weight: bold;
}

QToolButton[primary="true"]:hover,
QToolButton[primary="true"]:pressed {
    background-color: @ACCENT_HOVER@;
    color: @ACCENT_TEXT@;
}

QToolButton[secondary="true"] {
    background-color: @BASE@;
    color: @ACCENT@;
    border: 1px solid @ACCENT@;
    border-radius: 8px;
    padding: 8px 14px;
    font-weight: bold;
}

QToolButton[secondary="true"]:hover {
    background-color: @HOVER@;
}

QToolButton[headerAction="true"] {
    background-color: transparent;
    border: 1px solid @BORDER@;
    border-radius: 8px;
    padding: 7px 10px;
}

QToolButton[headerAction="true"]:hover {
    background-color: @HOVER@;
    border-color: @ACCENT@;
}

QPushButton {
    background-color: @BASE@;
    border: 1px solid @BORDER@;
    border-radius: 6px;
    padding: 6px 16px;
    color: @TEXT@;
}

QPushButton:hover {
    background-color: @HOVER@;
    border-color: @ACCENT@;
}

QPushButton:pressed {
    background-color: @SELECTED@;
}

QPushButton:disabled {
    color: @TEXT_DIM@;
    background-color: @WIN@;
    border-color: @BORDER@;
}

QPushButton#primaryButton {
    background-color: @ACCENT@;
    border: none;
    color: @ACCENT_TEXT@;
    font-weight: bold;
}

QPushButton#primaryButton:hover,
QPushButton#primaryButton:pressed {
    background-color: @ACCENT_HOVER@;
}

QPushButton[flat="true"] {
    background-color: transparent;
    border: none;
    border-radius: 6px;
    padding: 5px;
}

QPushButton[flat="true"]:hover {
    background-color: @HOVER@;
}

QPushButton[flat="true"]:pressed {
    background-color: @SELECTED@;
}

QPushButton[flat="true"]:disabled {
    background-color: transparent;
}

QLineEdit, QSpinBox, QComboBox {
    background-color: @INPUT_BG@;
    border: 1px solid @BORDER@;
    border-radius: 6px;
    padding: 5px 8px;
    color: @TEXT@;
    selection-background-color: @ACCENT@;
    selection-color: @ACCENT_TEXT@;
}

QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
    border: 1px solid @ACCENT@;
}

QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled {
    color: @TEXT_DIM@;
    background-color: @WIN@;
}

QComboBox::drop-down {
    border: none;
    width: 22px;
}

QComboBox QAbstractItemView {
    background-color: @MENU_BG@;
    border: 1px solid @BORDER@;
    selection-background-color: @SELECTED@;
    color: @TEXT@;
    outline: none;
}

QSpinBox::up-button, QSpinBox::down-button {
    background-color: @ALT@;
    border: none;
    width: 16px;
}

QSpinBox::up-button:hover, QSpinBox::down-button:hover {
    background-color: @HOVER@;
}

QTableView, QListView {
    background-color: @BASE@;
    alternate-background-color: @ALT@;
    border: 1px solid @BORDER@;
    border-radius: 8px;
    gridline-color: @BORDER@;
    selection-background-color: @SELECTED@;
    selection-color: @SELECTED_TEXT@;
    outline: none;
}

QTableView::item, QListView::item {
    padding: 6px 8px;
    border: none;
}

QTableView::item:hover, QListView::item:hover {
    background-color: @HOVER@;
}

QTableView::item:selected, QListView::item:selected {
    background-color: @SELECTED@;
    color: @SELECTED_TEXT@;
}

QHeaderView {
    background-color: @HEADER_BG@;
    border: none;
}

QHeaderView::section {
    background-color: @HEADER_BG@;
    color: @TEXT_DIM@;
    border: none;
    border-bottom: 1px solid @BORDER@;
    border-right: 1px solid @BORDER@;
    padding: 7px 8px;
    font-weight: bold;
}

QTableView QTableCornerButton::section {
    background-color: @HEADER_BG@;
    border: none;
    border-bottom: 1px solid @BORDER@;
}

QProgressBar {
    background-color: @ALT@;
    border: 1px solid @BORDER@;
    border-radius: 5px;
    text-align: center;
    color: @TEXT@;
    min-height: 16px;
}

QProgressBar::chunk {
    background-color: @ACCENT@;
    border-radius: 4px;
}

QMenu {
    background-color: @MENU_BG@;
    border: 1px solid @BORDER@;
    border-radius: 8px;
    padding: 6px;
}

QMenu::item {
    background-color: transparent;
    border-radius: 5px;
    padding: 7px 30px 7px 12px;
    color: @TEXT@;
}

QMenu::item:selected {
    background-color: @SELECTED@;
    color: @SELECTED_TEXT@;
}

QMenu::item:disabled {
    color: @TEXT_DIM@;
}

QMenu::separator {
    height: 1px;
    background: @BORDER@;
    margin: 5px 8px;
}

QSplitter::handle {
    background-color: @WIN@;
}

QSplitter::handle:vertical {
    height: 6px;
}

QSplitter::handle:hover {
    background-color: @ACCENT@;
}

QLabel {
    background-color: transparent;
    color: @TEXT@;
}

QLabel[header="true"] {
    font-size: 14px;
    font-weight: bold;
    color: @TEXT@;
}

QLabel[dim="true"] {
    color: @TEXT_DIM@;
}

QLabel[appTitle="true"] {
    font-size: 20px;
    font-weight: bold;
    color: @TEXT@;
}

QLabel[appSubtitle="true"] {
    font-size: 12px;
    color: @TEXT_DIM@;
}

QLabel[sectionCount="true"] {
    font-size: 11px;
    color: @TEXT_DIM@;
    background-color: @ALT@;
    border-radius: 8px;
    padding: 4px 8px;
}

QLabel[emptyState="true"] {
    font-size: 13px;
    color: @TEXT_DIM@;
    padding: 20px;
}

QLabel[status="ready"] {
    color: @SUCCESS@;
    background-color: @SUCCESS_BG@;
    border-radius: 10px;
    padding: 5px 10px;
    font-weight: bold;
}

QLabel[status="error"] {
    color: @ERROR@;
    background-color: @ERROR_BG@;
    border-radius: 10px;
    padding: 5px 10px;
    font-weight: bold;
}

QCheckBox, QRadioButton {
    background-color: transparent;
    color: @TEXT@;
    spacing: 8px;
}

QGroupBox {
    background-color: transparent;
    border: 1px solid @BORDER@;
    border-radius: 8px;
    margin-top: 14px;
    padding: 14px;
    font-weight: bold;
}

QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 12px;
    padding: 0 5px;
    color: @TEXT@;
}

QToolTip {
    background-color: @TOOLTIP_BG@;
    color: @TOOLTIP_TEXT@;
    border: 1px solid @BORDER@;
    border-radius: 6px;
    padding: 6px 9px;
}

QScrollBar:vertical {
    background-color: transparent;
    width: 10px;
    margin: 2px;
}

QScrollBar::handle:vertical {
    background-color: @SCROLL@;
    border-radius: 5px;
    min-height: 24px;
}

QScrollBar::handle:vertical:hover {
    background-color: @ACCENT@;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    height: 0px;
    background: none;
}

QScrollBar:horizontal {
    background-color: transparent;
    height: 10px;
    margin: 2px;
}

QScrollBar::handle:horizontal {
    background-color: @SCROLL@;
    border-radius: 5px;
    min-width: 24px;
}

QScrollBar::handle:horizontal:hover {
    background-color: @ACCENT@;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    width: 0px;
    background: none;
}

QStatusBar {
    background-color: @BASE@;
    border-top: 1px solid @BORDER@;
}

QTabWidget::pane {
    border: 1px solid @BORDER@;
    border-radius: 8px;
}

QTabBar::tab {
    background-color: transparent;
    border: none;
    border-radius: 6px;
    padding: 7px 14px;
    color: @TEXT_DIM@;
}

QTabBar::tab:hover {
    background-color: @HOVER@;
    color: @TEXT@;
}

QTabBar::tab:selected {
    background-color: @SELECTED@;
    color: @ACCENT@;
    font-weight: bold;
}
)QSS";

    for (auto it = c.constBegin(); it != c.constEnd(); ++it)
        qss.replace(it.key(), it.value());

    return qss;
}

QString Theme::styleSheet(bool dark)
{
    return buildStyleSheet(dark);
}

QString Theme::styleSheet()
{
    return styleSheet(isDark());
}
