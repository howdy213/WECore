/**
 * @file navsidebar.cpp
 * @brief Implementation of NavSideBar / NavIconButton.
 *
 * @author howdy213
 * @date 2026-10-17
 * @version 2.2.0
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
#include "WECore/utils/navsidebar.h"

#include "WECore/style/wstyle.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCoreApplication>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QtSvg/QSvgRenderer>

namespace {

// Width of the collapsed icon rail: the icon starts at 16px, is 20px wide and
// leaves 20px on the right, roughly symmetric with the left inset, so collapsing
// never leaves a large empty strip on the right.
constexpr int kBarWidth = 60;
constexpr int kExpandedWidth = 240;
constexpr int kButtonHeight = 44;
constexpr int kIconSize = 20;

/// Whether the surfaces around the bar are painted dark. A style that exposes a
/// theme decides it; otherwise the application palette does, which is what a
/// dark system style or a dark palette-based style sets.
bool darkSurface() {
    if (auto *style = we::style::WStyle::active()) {
        if (style->theme().compare(QString::fromLatin1(we::style::ThemeDark),
                                   Qt::CaseInsensitive) == 0)
            return true;
    }
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

/// Colors the bar paints with; resolved on every paint so a theme switch is
/// picked up without having to rebuild the widgets.
struct NavColors {
    QColor idle;
    QColor accent;
    QColor hoverBg;
    QColor activeBg;
    QColor background;
    QColor border;
};

NavColors navColors() {
    if (darkSurface()) {
        return NavColors{QColor(0xED, 0xED, 0xED), QColor(0x4C, 0xC2, 0xFF),
                         QColor(0x2D, 0x2D, 0x2D), QColor(0x38, 0x38, 0x38),
                         QColor(0x20, 0x20, 0x20), QColor(0x3A, 0x3A, 0x3A)};
    }
    return NavColors{QColor(0x1B, 0x1B, 0x1B), QColor(0x00, 0x78, 0xD4),
                     QColor(0xEE, 0xEE, 0xEE), QColor(0xE8, 0xE8, 0xE8),
                     QColor(0xF9, 0xF9, 0xF9), QColor(0xE5, 0xE5, 0xE5)};
}

/// The events a theme or palette switch is announced with.
bool isThemeEvent(const QEvent *event) {
    switch (event->type()) {
    case QEvent::PaletteChange:
    case QEvent::ApplicationPaletteChange:
    case QEvent::StyleChange:
    case QEvent::ThemeChange:
        return true;
    default:
        return false;
    }
}

} // namespace

NavIconButton::NavIconButton(const QString &svgResource, QWidget *parent)
    : QToolButton(parent), m_renderer(new QSvgRenderer(svgResource, this)) {
    setFixedSize(48, kButtonHeight);
    setCursor(Qt::PointingHandCursor);
    setCheckable(true);
    setAutoExclusive(true);
    setToolButtonStyle(Qt::ToolButtonIconOnly);
    setAttribute(Qt::WA_Hover, true);
}

void NavIconButton::setLabelText(const QString &text) { m_label = text; }

void NavIconButton::setExpanded(bool expanded) {
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    update();
}

void NavIconButton::enterEvent(QEnterEvent *event) {
    QToolButton::enterEvent(event);
    update();
}

void NavIconButton::leaveEvent(QEvent *event) {
    QToolButton::leaveEvent(event);
    update();
}

bool NavIconButton::event(QEvent *event) {
    const bool themeEvent = isThemeEvent(event);
    const bool handled = QToolButton::event(event);
    if (themeEvent)
        update();
    return handled;
}

void NavIconButton::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRect r = rect();
    const bool withLabel = m_expanded && !m_label.isEmpty();
    const NavColors c = navColors();

    // Fluent selection/hover background: a light grey rounded row with an extra
    // vertical accent bar on the left.
    if (isChecked() || underMouse()) {
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? c.activeBg : c.hoverBg);
        p.drawRoundedRect(r.adjusted(8, 3, -8, -3), 4, 4);
    }
    if (isChecked()) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.accent);
        p.drawRect(QRect(r.left(), r.top() + 8, 3, r.height() - 16));
    }

    if (!m_renderer || !m_renderer->isValid())
        return;

    // Render the monochrome SVG to an offscreen pixmap and tint it.
    const qreal dpr = devicePixelRatioF();
    QPixmap pm(QSize(kIconSize, kIconSize) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    {
        QPainter sp(&pm);
        sp.setRenderHint(QPainter::Antialiasing);
        m_renderer->render(&sp, QRectF(0, 0, kIconSize, kIconSize));
    }
    {
        QPainter tint(&pm);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(QRect(0, 0, kIconSize, kIconSize),
                      isChecked() ? c.accent : c.idle);
    }

    // Icons stay left-aligned in both states, so they never jump to the centre
    // while the bar collapses.
    const int iconLeft = 16;
    const QRect target(iconLeft, r.center().y() - kIconSize / 2, kIconSize,
                       kIconSize);
    p.drawPixmap(target, pm);

    if (withLabel) {
        QFont f = font();
        f.setPointSizeF(10.5);
        p.setFont(f);
        p.setPen(c.idle);
        const int textLeft = iconLeft + kIconSize + 14;
        const QRect textRect(textLeft, r.top(),
                             r.width() - textLeft - 10, r.height());
        const QString elided = QFontMetrics(f).elidedText(
            m_label, Qt::ElideRight, textRect.width());
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elided);
    }
}

/**
 * @brief Header hamburger button, painted with the same metrics as NavIconButton.
 *
 * Using a text glyph let the font's content box decide where the icon landed, so
 * it never lined up with the navigation icons below. Painting the three lines
 * ourselves keeps the same 16px left inset and hover shape as every nav item.
 */
class NavToggleButton : public QToolButton {
public:
    explicit NavToggleButton(QWidget *parent = nullptr) : QToolButton(parent) {
        // Exactly the size of NavIconButton. If the layout picked the size,
        // QToolButton's sizeHint (about 26px) would centre the button and clip
        // the right end of the lines.
        setFixedSize(48, kButtonHeight);
        setCursor(Qt::PointingHandCursor);
        setToolTip(QCoreApplication::translate("NavSideBar",
                                               "Expand or collapse the bar"));
        setAttribute(Qt::WA_Hover, true);
        setAutoRaise(true);
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        QToolButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent *event) override {
        QToolButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRect r = rect();
        const NavColors c = navColors();
        if (underMouse()) {
            p.setPen(Qt::NoPen);
            p.setBrush(c.hoverBg);
            p.drawRoundedRect(r.adjusted(8, 3, -8, -3), 4, 4);
        }

        // The three lines share the same 16px left guide as the navigation icons.
        QPen pen(c.idle, 2.0);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        const int left = 16 + 2;
        const int right = 16 + kIconSize - 2;
        const int cy = r.center().y();
        for (const int dy : {-6, 0, 6})
            p.drawLine(left, cy + dy, right, cy + dy);
    }
};

NavSideBar::NavSideBar(QWidget *parent) : QWidget(parent) {
    setFixedWidth(kBarWidth);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 10, 0, 10);
    root->setSpacing(4);

    // Fluent header: the hamburger button lives in a container as wide as the
    // collapsed rail, so its horizontal position is identical in both states;
    // the application badge appears to the right of it only when expanded.
    auto *header = new QHBoxLayout;
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(8);

    m_headerBar = new QWidget(this);
    m_headerBar->setFixedSize(kBarWidth, kButtonHeight);
    auto *barLayout = new QHBoxLayout(m_headerBar);
    barLayout->setContentsMargins(0, 0, 0, 0);
    barLayout->setSpacing(0);

    // Self-painted hamburger button: it shares the 16px left guide and the same
    // hover background as the navigation items, so the icon stays aligned with
    // the icons below in both states.
    m_toggle = new NavToggleButton(m_headerBar);
    m_toggle->setVisible(false);
    barLayout->addWidget(m_toggle, 0, Qt::AlignLeft | Qt::AlignVCenter);

    // Top application badge: text comes from setLogoText, hidden when empty.
    m_logo = new QLabel(this);
    m_logo->setAlignment(Qt::AlignCenter);
    m_logo->setFixedSize(36, 36);
    m_logo->setStyleSheet(QStringLiteral(
        "QLabel{background:#0078D4;color:#FFFFFF;border-radius:9px;"
        "font-family:'Microsoft YaHei';font-size:14pt;font-weight:bold;}"));
    m_logo->setVisible(false);

    header->addWidget(m_headerBar, 0, Qt::AlignLeft);
    header->addWidget(m_logo, 0, Qt::AlignVCenter);
    header->addStretch(1);
    m_headerLayout = header;
    root->addLayout(header);
    root->addSpacing(6);
    connect(m_toggle, &QToolButton::clicked, this,
            [this]() { setExpanded(!m_expanded); });

    m_navLayout = new QVBoxLayout;
    m_navLayout->setContentsMargins(0, 0, 0, 0);
    m_navLayout->setSpacing(4);
    root->addLayout(m_navLayout);

    root->addStretch(1);

    m_footerLayout = new QVBoxLayout;
    m_footerLayout->setContentsMargins(0, 0, 0, 0);
    m_footerLayout->setSpacing(4);
    root->addLayout(m_footerLayout);

    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);
    connect(m_group, &QButtonGroup::idClicked, this, [this](int id) {
        if (m_stack)
            m_stack->setCurrentIndex(id);
        emit itemActivated(id);
    });
}

void NavSideBar::setLogoText(const QString &text) {
    if (!m_logo)
        return;
    m_logo->setText(text);
    m_logo->setVisible(m_expanded && !text.isEmpty());
}

void NavSideBar::addNavItem(const QString &svgResource,
                            const QString &tooltip) {
    appendButton(svgResource, tooltip, false);
}

void NavSideBar::addFooterItem(const QString &svgResource,
                               const QString &tooltip) {
    appendButton(svgResource, tooltip, true);
}

void NavSideBar::clearItems() {
    // Take the layout items out before deleting the buttons, so QLayout never
    // holds a dangling item while a button is destroyed.
    auto clearLayout = [this](QVBoxLayout *layout) {
        while (QLayoutItem *item = layout->takeAt(0)) {
            if (QWidget *widget = item->widget()) {
                if (auto *button = qobject_cast<QToolButton *>(widget))
                    m_group->removeButton(button);
                delete widget;
            }
            delete item;
        }
    };
    clearLayout(m_navLayout);
    clearLayout(m_footerLayout);
    m_buttons.clear();
}

void NavSideBar::appendButton(const QString &svgResource,
                              const QString &tooltip, bool footer) {
    auto *btn = new NavIconButton(svgResource, this);
    btn->setToolTip(tooltip);
    const int id = m_buttons.size();
    m_group->addButton(btn, id);
    m_buttons.append(btn);

    QVBoxLayout *lay = footer ? m_footerLayout : m_navLayout;
    lay->addWidget(btn);
    btn->setLabelText(tooltip);
    // Apply the current expanded state on creation as well; otherwise creating
    // the bar first and enabling expansion later would leave the width expanded
    // while the buttons still look collapsed.
    btn->setExpanded(m_expanded);
    updateButtonGeometries();

    if (id == 0)
        btn->setChecked(true);
}

void NavSideBar::connectStack(QStackedWidget *stackedWidget) {
    m_stack = stackedWidget;
    if (m_stack)
        m_stack->setCurrentIndex(0);
}

void NavSideBar::setCurrentIndex(int index) {
    if (index < 0 || index >= m_buttons.size())
        return;
    m_buttons.at(index)->setChecked(true);
    // Programmatic switching (startup default page / settings entry) must also
    // switch the content page, not just highlight the button.
    if (m_stack)
        m_stack->setCurrentIndex(index);
}

void NavSideBar::setExpandable(bool expandable) {
    m_expandable = expandable;
    if (m_toggle)
        m_toggle->setVisible(expandable);
    // Expanded by default when collapsible, matching the default Fluent
    // NavigationView appearance.
    m_expanded = expandable;
    applyExpandedState();
    setFixedWidth(expandable ? kExpandedWidth : kBarWidth);
    updateButtonGeometries();
}

void NavSideBar::setExpanded(bool expanded) {
    if (!m_expandable || m_expanded == expanded)
        return;
    m_expanded = expanded;
    if (expanded) {
        // Expanding: the labels slide out together with the width, so the
        // animation does not have to wait.
        applyExpandedState();
        animateWidth(kExpandedWidth);
    } else {
        // Collapsing: animate the width first and switch to the icon-only form
        // afterwards, so the labels do not vanish abruptly at the start.
        animateWidth(kBarWidth, true);
    }
}

void NavSideBar::applyExpandedState() {
    for (NavIconButton *btn : m_buttons)
        btn->setExpanded(m_expanded);

    if (m_headerLayout)
        m_headerLayout->setContentsMargins(0, 0, 0, 0);
    if (m_logo)
        m_logo->setVisible(m_expanded && !m_logo->text().isEmpty());
}

void NavSideBar::updateButtonGeometries() {
    // The button spans the whole bar and the icon is painted from 16px, so it
    // lines up with the left edge of the hamburger button.
    const int buttonWidth = qMax(kBarWidth, width());
    for (NavIconButton *btn : m_buttons)
        btn->setFixedWidth(buttonWidth);
}

void NavSideBar::animateWidth(int target, bool switchAfter) {
    if (m_widthAnim) {
        m_widthAnim->stop();
        m_widthAnim = nullptr;
    }
    auto *anim = new QVariantAnimation(this);
    anim->setStartValue(width());
    anim->setEndValue(target);
    anim->setDuration(160);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) {
                setFixedWidth(value.toInt());
                updateButtonGeometries();
            });
    if (switchAfter) {
        connect(anim, &QVariantAnimation::finished, this, [this]() {
            applyExpandedState();
            updateButtonGeometries();
        });
    }
    connect(anim, &QObject::destroyed, this, [this, anim]() {
        if (m_widthAnim == anim)
            m_widthAnim = nullptr;
    });
    m_widthAnim = anim;
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void NavSideBar::paintEvent(QPaintEvent *) {
    const NavColors c = navColors();
    QPainter p(this);
    p.fillRect(rect(), c.background);
    p.setPen(c.border);
    p.drawLine(width() - 1, 0, width() - 1, height());
}

bool NavSideBar::event(QEvent *event) {
    // A theme or palette switch changes the colors resolved in paintEvent(), so
    // the whole bar (including its buttons) has to be repainted.
    const bool themeEvent = isThemeEvent(event);
    const bool handled = QWidget::event(event);
    if (themeEvent) {
        for (NavIconButton *btn : m_buttons)
            btn->update();
        if (m_toggle)
            m_toggle->update();
        update();
    }
    return handled;
}
