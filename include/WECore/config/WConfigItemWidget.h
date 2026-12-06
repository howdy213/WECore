/**
 * @file WConfigItemWidget.h
 * @brief Row widget holding one configuration item and its editor.
 *
 * @author howdy213
 * @date 2026-09-25
 * @version 2.1.0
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
#ifndef WCONFIGITEMWIDGET_H
#define WCONFIGITEMWIDGET_H

#include "WConfigDataBase.h"
#include "WConfigEditorBase.h"
#include <QLabel>
#include <QStringList>
#include <QToolButton>
#include <QVariant>
#include <QWidget>

namespace we::config {

// Full shows a title row + description; Compact is for groups/inline and shows
// only the editor; Inline places the title to the left, on the same row as the
// editor (reset/undo buttons on the right).
enum class WConfigItemWidgetStyle { Full, Compact, Inline };

// Renders a single config item: title, description, the type-specific editor and
// reset/undo buttons, per the chosen WConfigItemWidgetStyle.
class WE_EXPORT WConfigItemWidget : public QWidget {
    Q_OBJECT
public:
    explicit WConfigItemWidget(WConfigDataBase *data,
                               WConfigItemWidgetStyle style =
                                   WConfigItemWidgetStyle::Full,
                               QWidget *parent = nullptr);

    WConfigDataBase *configData() const { return m_data; }
    QVariant currentValue() const;
    void setCurrentValue(const QVariant &value);
    void setSelected(bool selected);

    // Accessors for item-level layout adjusters (each may be nullptr):
    // - title label (present for Full/Inline; none for Compact)
    // - value editor (scalar/custom editors; none for Action, special for Array/Object)
    // - description label (Full only)
    QLabel *titleWidget() const { return m_nameLabel; }
    WConfigEditorBase *valueEditor() const { return m_editor; }
    QLabel *descriptionWidget() const { return m_descLabel; }
    // Container widget of a container-only custom item ("display"), or nullptr
    // when the item is an ordinary editor. Add content to this widget's layout.
    QWidget *editorWidget() const {
        return m_editor ? m_editor->editorWidget() : nullptr;
    }

    // Visibility control (used to suppress title/description in merged groups).
    void setShowTitle(bool show);
    void setShowDescription(bool show);
    // Write displayName + description into the tooltip (for flattened display).
    void setStyleTooltip();
    // Caller-driven refresh: editor re-reads data, then updateState() re-applies the
    // presentation state.
    void refresh();
    // Unified presentation state: read-only/disabled (from item properties), undo
    // button visibility (from the modified state) and rule-based visibility. This is
    // the single entry point the settings UI calls when a dependency changes.
    void updateState();
    // Applies the rule set with WConfigItemInfo::visibleWhen(): the item is shown
    // while the item it depends on holds one of the listed temporary values. Does
    // nothing without a rule. WConfigWidget calls this whenever the UI changes a
    // temporary value, because the item that changed is not necessarily the one the
    // rule points at.
    void updateVisibility();
    // The item whose temporary value decides this item's visibility (visibleWhen),
    // or nullptr when the item is always shown. Used to build the dependency map.
    WConfigDataBase *visibilitySource() const { return m_visibilitySource; }
signals:
    void clicked(we::config::WConfigItemWidget *widget);
    void valueChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void onUndo();
    void onResetToDefault();

private:
    WConfigEditorBase *createValueWidget();
    void createButtons(); // Create the reset/undo buttons (shared by Full's title row and Inline)
    void updateUndoVisibility();
    // Resolves the item the visibility rule points at; run once, from the constructor.
    void resolveVisibilityRule();
    void applyReadOnly();
    void applyTitleVisibility();
    QLabel *m_nameLabel = nullptr;
    QLabel *m_descLabel = nullptr;
    QToolButton *m_resetButton = nullptr;
    WConfigDataBase *m_data = nullptr;
    WConfigEditorBase *m_editor = nullptr;
    QToolButton *m_undoButton = nullptr;
    QSharedPointer<WConfigItemRef> m_itemRef;
    // Visibility rule (see updateVisibility()): the item whose temporary value
    // decides, the values that show this item, and the state last applied.
    WConfigDataBase *m_visibilitySource = nullptr;
    QStringList m_visibilityValues;
    bool m_ruleShown = true;
    bool m_showTitle = true;
    bool m_showDesc = true;
    // Display-only custom editors (WConfigCustomType::suppressEditButtons) are
    // rendered without the reset-to-default and undo buttons.
    bool m_suppressButtons = false;
};

} // namespace we::config

#endif // WCONFIGITEMWIDGET_H