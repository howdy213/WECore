/**
 * @file wskystyle.cpp
 * @brief Implementation of the "Sky" look style.
 *
 * @author howdy213
 * @date 2026-11-14
 * @version 3.0.0
 *
 * Copyright 2025-2026 howdy213
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "WECore/style/wskystyle.h"

#include <QApplication>
#include <QDebug>
#include <QPalette>

namespace we::style {

namespace {

/// Palette the application had before the first Sky sheet was installed; the
/// light theme restores it, the dark theme replaces it.
QPalette s_originalPalette;
bool s_originalPaletteCaptured = false;
/// Whether the dark palette is currently installed by this style.
bool s_darkPaletteApplied = false;

/// Palette of the dark theme.
///
/// The sheet alone cannot paint what is drawn from the palette: scroll-area
/// viewports, plain containers that fill their background and the tab widget's
/// own frame keep the platform (light) palette and would stay white under a dark
/// sheet, leaving light text on a light background. Setting the palette as well
/// keeps every such surface dark.
QPalette darkPalette() {
    QPalette p;
    p.setColor(QPalette::Window, QColor(0x1C, 0x20, 0x28));
    p.setColor(QPalette::WindowText, QColor(0xE4, 0xE8, 0xF0));
    p.setColor(QPalette::Base, QColor(0x24, 0x2A, 0x34));
    p.setColor(QPalette::AlternateBase, QColor(0x20, 0x26, 0x2F));
    p.setColor(QPalette::ToolTipBase, QColor(0x24, 0x2A, 0x34));
    p.setColor(QPalette::ToolTipText, QColor(0xE4, 0xE8, 0xF0));
    p.setColor(QPalette::PlaceholderText, QColor(0x98, 0xA2, 0xB3));
    p.setColor(QPalette::Text, QColor(0xE4, 0xE8, 0xF0));
    p.setColor(QPalette::Button, QColor(0x24, 0x2A, 0x34));
    p.setColor(QPalette::ButtonText, QColor(0xE4, 0xE8, 0xF0));
    p.setColor(QPalette::BrightText, QColor(0xFF, 0x6B, 0x6B));
    p.setColor(QPalette::Link, QColor(0x5A, 0xA9, 0xFF));
    p.setColor(QPalette::LinkVisited, QColor(0xB0, 0x9B, 0xFF));
    p.setColor(QPalette::Highlight, QColor(0x21, 0x45, 0x6E));
    p.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    p.setColor(QPalette::Light, QColor(0x3C, 0x45, 0x53));
    p.setColor(QPalette::Midlight, QColor(0x32, 0x3A, 0x48));
    p.setColor(QPalette::Mid, QColor(0x2C, 0x33, 0x3F));
    p.setColor(QPalette::Dark, QColor(0x14, 0x18, 0x1E));
    p.setColor(QPalette::Shadow, QColor(0x0E, 0x11, 0x16));
    p.setColor(QPalette::Disabled, QPalette::WindowText,
               QColor(0x6B, 0x73, 0x80));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x6B, 0x73, 0x80));
    p.setColor(QPalette::Disabled, QPalette::ButtonText,
               QColor(0x6B, 0x73, 0x80));
    p.setColor(QPalette::Disabled, QPalette::Base, QColor(0x20, 0x24, 0x2C));
    p.setColor(QPalette::Disabled, QPalette::Button, QColor(0x20, 0x24, 0x2C));
    p.setColor(QPalette::Disabled, QPalette::Highlight,
               QColor(0x2C, 0x33, 0x3F));
    return p;
}

/// Colors of one theme, used to fill the tokens of the sheet below.
struct SkyColors {
    QString window;             ///< Application background.
    QString surface;            ///< Cards, inputs, tables, tab bodies.
    QString header;             ///< Table headers, tab strip, empty list rows.
    QString text;
    QString textMuted;
    QString textDisabled;
    QString border;             ///< Card and container border.
    QString controlBorder;      ///< Input and button border.
    QString accent;
    QString hover;
    QString pressed;
    QString selection;
    QString selectionText;
    QString gridline;
    QString scrollHandle;
    QString scrollHandleHover;
};

SkyColors skyColors(bool dark) {
    SkyColors c;
    if (dark) {
        c.window = QStringLiteral("#1C2028");
        c.surface = QStringLiteral("#242A34");
        c.header = QStringLiteral("#20262F");
        c.text = QStringLiteral("#E4E8F0");
        c.textMuted = QStringLiteral("#98A2B3");
        c.textDisabled = QStringLiteral("#6B7380");
        c.border = QStringLiteral("#323A48");
        c.controlBorder = QStringLiteral("#3C4553");
        c.accent = QStringLiteral("#5AA9FF");
        c.hover = QStringLiteral("#2C333F");
        c.pressed = QStringLiteral("#363E4B");
        c.selection = QStringLiteral("#21456E");
        c.selectionText = QStringLiteral("#FFFFFF");
        c.gridline = QStringLiteral("#2C333F");
        c.scrollHandle = QStringLiteral("#414A59");
        c.scrollHandleHover = QStringLiteral("#4E5868");
    } else {
        c.window = QStringLiteral("#F3F3F3");
        c.surface = QStringLiteral("#FFFFFF");
        c.header = QStringLiteral("#F7F7F7");
        c.text = QStringLiteral("#333333");
        c.textMuted = QStringLiteral("#666666");
        c.textDisabled = QStringLiteral("#A6A6A6");
        c.border = QStringLiteral("#E1E1E1");
        c.controlBorder = QStringLiteral("#D0D0D0");
        c.accent = QStringLiteral("#0078D4");
        c.hover = QStringLiteral("#F0F0F0");
        c.pressed = QStringLiteral("#E1E1E1");
        c.selection = QStringLiteral("#E1EFFB");
        c.selectionText = QStringLiteral("#333333");
        c.gridline = QStringLiteral("#EEEEEE");
        c.scrollHandle = QStringLiteral("#D8D8D8");
        c.scrollHandleHover = QStringLiteral("#C4C4C4");
    }
    return c;
}

/// Replaces every "@name" token of @p sheet with the matching color or icon.
QString fillTokens(QString sheet, const SkyColors &c, bool dark) {
    // The arrow glyphs are embedded in WECore (":/wecore/icons"), so the sheet
    // renders the same in every host whether or not a plugin is loaded. The dark
    // theme needs the light variant of the glyphs to stay visible.
    const QString chevronDown =
        dark ? QStringLiteral("chevron-down-light.svg")
             : QStringLiteral("chevron-down.svg");
    const QString chevronUp = dark ? QStringLiteral("chevron-up-light.svg")
                                   : QStringLiteral("chevron-up.svg");

    sheet.replace(QLatin1String("@window"), c.window);
    sheet.replace(QLatin1String("@surface"), c.surface);
    sheet.replace(QLatin1String("@header"), c.header);
    sheet.replace(QLatin1String("@textMuted"), c.textMuted);
    sheet.replace(QLatin1String("@textDisabled"), c.textDisabled);
    sheet.replace(QLatin1String("@text"), c.text);
    sheet.replace(QLatin1String("@controlBorder"), c.controlBorder);
    sheet.replace(QLatin1String("@border"), c.border);
    sheet.replace(QLatin1String("@accent"), c.accent);
    sheet.replace(QLatin1String("@hover"), c.hover);
    sheet.replace(QLatin1String("@pressed"), c.pressed);
    sheet.replace(QLatin1String("@selectionText"), c.selectionText);
    sheet.replace(QLatin1String("@selection"), c.selection);
    sheet.replace(QLatin1String("@gridline"), c.gridline);
    sheet.replace(QLatin1String("@scrollHandleHover"), c.scrollHandleHover);
    sheet.replace(QLatin1String("@scrollHandle"), c.scrollHandle);
    sheet.replace(QLatin1String("@chevronDown"), chevronDown);
    sheet.replace(QLatin1String("@chevronUp"), chevronUp);
    return sheet;
}

/// The "Sky" sheet; the tokens are filled by fillTokens() for the light or the
/// dark theme. The rules themselves are shared, so both themes stay in sync.
QString builtinSheet(bool dark) {
    const QString sheet = QStringLiteral(R"(
QWidget { font-family:'Microsoft YaHei','Segoe UI'; font-size:12px; color:@text; }
QMainWindow, QDialog { background:@window; }
QMainWindow::separator { background:@border; width:1px; height:1px; }
QToolBar, QStatusBar, QMenuBar, QMenu { background:@window; color:@text; }
QMenuBar::item { background:transparent; padding:4px 8px; }
QMenuBar::item:selected, QMenu::item:selected { background:@hover; }
QMenu::separator { height:1px; background:@border; margin:4px 6px; }
QGroupBox { background:@surface; border:1px solid @border; border-radius:8px;
            margin-top:0px; padding:30px 12px 10px 12px; }
QGroupBox::title { subcontrol-origin:padding; subcontrol-position:top left;
                   left:12px; top:8px; padding:0px; color:@textMuted;
                   font-weight:bold; }
QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit, QPlainTextEdit, QTextEdit {
    background:@surface; border:1px solid @controlBorder; border-radius:6px;
    padding:3px 6px; color:@text; selection-background-color:@selection;
    selection-color:@selectionText;
}
QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus,
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus {
    border:1px solid @accent; }
QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled,
QLineEdit:disabled, QPlainTextEdit:disabled, QTextEdit:disabled {
    background:@window; color:@textDisabled; }
QComboBox { padding-right:24px; }
QComboBox::drop-down { subcontrol-origin:padding; subcontrol-position:top right;
                       width:22px; border:none; }
QComboBox::down-arrow { image:url(:/wecore/icons/@chevronDown);
                        width:10px; height:10px; }
QComboBox::down-arrow:on { image:url(:/wecore/icons/@chevronUp); }
QComboBox QAbstractItemView { background:@surface; border:1px solid @controlBorder;
                              border-radius:6px; padding:2px;
                              selection-background-color:@selection;
                              selection-color:@selectionText; outline:none; }
QSpinBox, QDoubleSpinBox { padding-right:22px; }
QSpinBox::up-button, QDoubleSpinBox::up-button {
    subcontrol-origin:border; subcontrol-position:top right;
    width:20px; border-left:1px solid @border; border-top:1px solid @border;
    border-top-right-radius:5px; background:@surface; }
QSpinBox::down-button, QDoubleSpinBox::down-button {
    subcontrol-origin:border; subcontrol-position:bottom right;
    width:20px; border-left:1px solid @border; border-bottom:1px solid @border;
    border-bottom-right-radius:5px; background:@surface; }
QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover,
QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover {
    background:@hover; }
QSpinBox::up-button:pressed, QDoubleSpinBox::up-button:pressed,
QSpinBox::down-button:pressed, QDoubleSpinBox::down-button:pressed {
    background:@pressed; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {
    image:url(:/wecore/icons/@chevronUp); width:9px; height:9px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {
    image:url(:/wecore/icons/@chevronDown); width:9px; height:9px; }
QTextBrowser { background:@surface; border:none; }
QTableWidget, QTableView { background:@surface; border:1px solid @border;
                           gridline-color:@gridline;
                           selection-background-color:@selection;
                           selection-color:@selectionText; }
QHeaderView::section { background:@header; border:none;
                       border-bottom:1px solid @border; padding:4px;
                       color:@textMuted; }
QListWidget, QListView, QTreeWidget, QTreeView {
    background:@surface; border:1px solid @border; border-radius:6px;
    alternate-background-color:@header; selection-background-color:@selection;
    selection-color:@selectionText; }
QListView::item, QTreeView::item, QListWidget::item { padding:3px 4px; }
QListView::item:hover, QTreeView::item:hover, QListWidget::item:hover {
    background:@hover; }
QCheckBox, QRadioButton { spacing:8px; }
QPushButton, QToolButton { background:@surface; color:@text;
                           border:1px solid @controlBorder; border-radius:6px;
                           padding:4px 12px; }
QPushButton:hover, QToolButton:hover { background:@hover; }
QPushButton:pressed, QToolButton:pressed { background:@pressed; }
QPushButton:disabled, QToolButton:disabled { background:@window;
                                             color:@textDisabled; }
QPushButton:checked, QToolButton:checked { background:@selection;
                                           color:@selectionText;
                                           border-color:@accent; }
QPushButton:default { border-color:@accent; }
QTabWidget::pane { background:@surface; border:1px solid @border;
                   border-radius:8px; }
QTabBar::tab { background:@header; color:@textMuted; border:1px solid @border;
               border-bottom:none; border-top-left-radius:6px;
               border-top-right-radius:6px; padding:5px 12px;
               margin-right:2px; }
QTabBar::tab:hover { background:@hover; }
QTabBar::tab:selected { background:@surface; color:@text; }
QSlider::groove:horizontal { background:@border; height:4px; border-radius:2px; }
QSlider::sub-page:horizontal { background:@accent; border-radius:2px; }
QSlider::handle:horizontal { background:@surface; border:1px solid @controlBorder;
                             width:12px; margin:-5px 0; border-radius:6px; }
QProgressBar { background:@surface; border:1px solid @border; border-radius:6px;
               text-align:center; }
QProgressBar::chunk { background:@accent; border-radius:5px; }
QScrollBar:vertical { background:transparent; width:12px; margin:0; }
QScrollBar::handle:vertical { background:@scrollHandle; min-height:24px;
                              border-radius:5px; }
QScrollBar::handle:vertical:hover { background:@scrollHandleHover; }
QScrollBar:horizontal { background:transparent; height:12px; margin:0; }
QScrollBar::handle:horizontal { background:@scrollHandle; min-width:24px;
                                border-radius:5px; }
QScrollBar::handle:horizontal:hover { background:@scrollHandleHover; }
QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }
QToolTip { background:@surface; color:@text; border:1px solid @border;
           padding:2px 4px; }
QSplitter::handle { background:@border; }
)");
    return fillTokens(sheet, skyColors(dark), dark);
}

} // namespace

WSkyStyle::WSkyStyle(QObject *parent) : WStyle(parent) {}

WSkyStyle::~WSkyStyle() {
    // Another implementation is taking over (it is already the active one): the
    // dark palette has to leave with this style, otherwise palette-painted
    // surfaces stay dark underneath the next style's sheet.
    if (!s_darkPaletteApplied || !qApp)
        return;
    if (WStyle::active() && dynamic_cast<WSkyStyle *>(WStyle::active()))
        return;
    qApp->setPalette(s_originalPalette);
    s_darkPaletteApplied = false;
}

QString WSkyStyle::styleName() const {
    return QString::fromLatin1(StyleSky);
}

QStringList WSkyStyle::themeOptions() {
    return QStringList() << QString::fromLatin1(ThemeLight)
                         << QString::fromLatin1(ThemeDark);
}

QStringList WSkyStyle::themes() const { return themeOptions(); }

QString WSkyStyle::theme() const { return m_theme; }

bool WSkyStyle::setTheme(const QString &theme) {
    if (!themes().contains(theme, Qt::CaseInsensitive)) {
        qWarning() << "WSkyStyle::setTheme: unknown theme" << theme;
        return false;
    }
    if (m_theme.compare(theme, Qt::CaseInsensitive) == 0)
        return true;
    m_theme = theme.toLower();
    return apply();
}

bool WSkyStyle::apply() {
    // A style sheet is meant to replace the platform look, so first drop any
    // style another implementation installed. setStyleSheet() is a member of
    // QApplication, so it has to be called on the application instance.
    restoreBaseStyle();

    // The palette is captured once, before this style changed it, so the light
    // theme can always put the platform one back.
    if (!s_originalPaletteCaptured) {
        s_originalPalette = qApp->palette();
        s_originalPaletteCaptured = true;
    }
    const bool dark = (theme().compare(QString::fromLatin1(ThemeDark),
                                       Qt::CaseInsensitive) == 0);
    qApp->setPalette(dark ? darkPalette() : s_originalPalette);
    s_darkPaletteApplied = dark;
    qApp->setStyleSheet(loadStyleSheet());
    refreshCustomStyleProperty(theme());
    return true;
}

QString WSkyStyle::loadStyleSheet() const {
    if (!styleFile().isEmpty()) {
        const QString custom = readStyleFile(styleFile());
        if (!custom.isEmpty())
            return custom;
        qWarning() << "WSkyStyle: cannot read style file" << styleFile()
                   << "- falling back to the built-in sheet";
    }
    const bool dark = (theme().compare(QString::fromLatin1(ThemeDark),
                                       Qt::CaseInsensitive) == 0);
    QString sheet = builtinSheet(dark);
    if (!themeFile().isEmpty()) {
        const QString extra = readStyleFile(themeFile());
        if (!extra.isEmpty()) {
            sheet += QLatin1Char('\n');
            sheet += extra;
        }
    }
    return sheet;
}

} // namespace we::style
