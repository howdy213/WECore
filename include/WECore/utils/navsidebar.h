/**
 * @file navsidebar.h
 * @brief Fluent-style navigation bar that drives a page stack.
 *
 * Supports two presentations: a narrow icon rail (collapsed) and an expanded
 * panel that also shows item labels. Owners may enable the expand/collapse
 * behaviour with setExpandable(); when it is off the bar keeps its original
 * fixed-width rail appearance.
 *
 * @author howdy213
 * @date 2026-10-17
 * @version 2.3.0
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
#ifndef NAVSIDEBAR_H
#define NAVSIDEBAR_H

#include <QColor>
#include <QToolButton>
#include <QVector>
#include <QWidget>

class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QStackedWidget;
class QVBoxLayout;
class QSvgRenderer;
class QVariantAnimation;

/**
 * @brief A single navigation icon button.
 *
 * Draws its own Fluent-style background (checked = accent tint, hover = light
 * gray) and tints a monochrome SVG resource with the idle or accent color.
 * In expanded mode the button also paints its label to the right of the icon.
 */
class NavIconButton : public QToolButton {
    Q_OBJECT
public:
    explicit NavIconButton(const QString &svgResource, QWidget *parent = nullptr);

    /// Label painted next to the icon when the bar is expanded.
    void setLabelText(const QString &text);
    /// Switches between the centred-icon rail look and the icon + label look.
    void setExpanded(bool expanded);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    /// Repaints when the style or palette switches between light and dark.
    bool event(QEvent *event) override;

private:
    QSvgRenderer *m_renderer = nullptr;
    QString m_label;
    bool m_expanded = false;
};

/**
 * @brief Fluent-style navigation bar: 56px icon rail, expandable to a panel.
 *
 * Holds a top application logo, a main item group, and a footer item group
 * (for example "settings"). Button indexes follow the order they are added and
 * map onto the connected QStackedWidget's page indexes; owners that drive
 * something else simply handle itemActivated().
 */
class NavSideBar : public QWidget {
    Q_OBJECT
public:
    explicit NavSideBar(QWidget *parent = nullptr);

    /// Sets the square logo label text shown at the top; empty text hides it.
    void setLogoText(const QString &text);

    /// Appends a main navigation item.
    void addNavItem(const QString &svgResource, const QString &tooltip);
    /// Appends a footer navigation item (same index sequence, e.g. "settings").
    void addFooterItem(const QString &svgResource, const QString &tooltip);

    /// Removes and deletes every navigation item, so the owner can rebuild the
    /// bar from scratch (for example when contributed pages change). The bound
    /// stacked widget is left untouched.
    void clearItems();

    /// Binds the stacked widget switched by the bar and shows its first page.
    void connectStack(QStackedWidget *stackedWidget);
    /// Selects the button (and page, when a stack is bound) at @p index.
    void setCurrentIndex(int index);

    /// Enables the expand/collapse toggle (Fluent NavigationView behaviour).
    void setExpandable(bool expandable);
    /// Expands or collapses the bar; ignored when it is not expandable.
    void setExpanded(bool expanded);
    bool isExpanded() const { return m_expanded; }

signals:
    /// Emitted when any navigation item is activated, so the owner can react.
    void itemActivated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    /// Repaints when the style or palette switches between light and dark.
    bool event(QEvent *event) override;

private:
    void appendButton(const QString &svgResource, const QString &tooltip,
                      bool footer);
    void updateButtonGeometries();
    // When switchAfter is true, the expanded/collapsed look of the buttons is
    // applied only after the width animation has finished.
    void animateWidth(int target, bool switchAfter = false);
    void applyExpandedState();

    QLabel *m_logo = nullptr;
    QToolButton *m_toggle = nullptr;
    QWidget *m_headerBar = nullptr; // Fixed 56px wide so the toggle never moves
    QHBoxLayout *m_headerLayout = nullptr;
    QVBoxLayout *m_navLayout = nullptr;
    QVBoxLayout *m_footerLayout = nullptr;
    QButtonGroup *m_group = nullptr;
    QStackedWidget *m_stack = nullptr;
    QVector<NavIconButton *> m_buttons;
    QVariantAnimation *m_widthAnim = nullptr;
    bool m_expandable = false;
    bool m_expanded = false;
};

#endif // NAVSIDEBAR_H
