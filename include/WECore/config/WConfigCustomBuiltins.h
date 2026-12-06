/**
 * @file WConfigCustomBuiltins.h
 * @brief Built-in custom editors: path browser and color picker.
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
#ifndef WCONFIGCUSTOMBUILTINS_H
#define WCONFIGCUSTOMBUILTINS_H

#include "WECore/def/wedef.h"
#include "WConfigCustomType.h"
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QWidget>

namespace we::config {

// Path browse editor: QLineEdit + browse button.
class WE_EXPORT WConfigPathEditor : public QWidget, public WCustomEditorInterface {
    Q_OBJECT
public:
    explicit WConfigPathEditor(QWidget *parent = nullptr);

    QVariant editValue() const override;         // Returns the current path string
    void setEditValue(const QVariant &v) override; // Sets the path (does not emit valueEdited)

    // Browse mode: true = directory selection (QFileDialog::getExistingDirectory), false = file selection
    void setDirectoryMode(bool isDir);

signals:
    void valueEdited();

private slots:
    void onBrowse();

private:
    QLineEdit *m_edit = nullptr;
    bool m_directory = true;
};

// Color picker editor: a #RRGGBB value in a line edit, next to a swatch that opens QColorDialog.
class WE_EXPORT WConfigColorEditor : public QWidget, public WCustomEditorInterface {
    Q_OBJECT
public:
    explicit WConfigColorEditor(QWidget *parent = nullptr);

    QVariant editValue() const override;           // Returns the current color as "#rrggbb"
    void setEditValue(const QVariant &v) override; // Sets the color (does not emit valueEdited)

signals:
    void valueEdited();

private slots:
    void onPick();

private:
    void updateSwatch();

    QLineEdit *m_edit = nullptr;
    QPushButton *m_swatch = nullptr;
};

// Display-only editor: renders the item value as plain read-only text. It emits
// no valueEdited (nothing can be typed), and the item widget omits the reset and
// undo buttons for it (see WConfigCustomType::suppressEditButtons).
class WE_EXPORT WConfigLabelEditor : public QWidget, public WCustomEditorInterface {
    Q_OBJECT
public:
    explicit WConfigLabelEditor(QWidget *parent = nullptr);

    QVariant editValue() const override;           // Returns the displayed text
    void setEditValue(const QVariant &v) override; // Sets the displayed text

signals:
    // Declared only to satisfy the editor contract; never emitted.
    void valueEdited();

private:
    QLabel *m_label = nullptr;
};

// Container-only editor: an empty host widget with a vertical layout. It creates
// no child widget and holds no value; the caller retrieves it through
// WConfigEditorCustom::editorWidget() (or WConfigItemWidget::editorWidget()) and
// adds its own content. Items using it are never persisted.
class WE_EXPORT WConfigDisplayEditor : public QWidget, public WCustomEditorInterface {
    Q_OBJECT
public:
    explicit WConfigDisplayEditor(QWidget *parent = nullptr);

    QVariant editValue() const override;           // Always invalid; nothing is stored
    void setEditValue(const QVariant &v) override; // No-op

signals:
    // Declared only to satisfy the editor contract; never emitted.
    void valueEdited();
};

// Registers the built-in custom types (such as "path", "color", "label" and
// "display"). Called on first use of the registry instance().
WE_EXPORT void registerBuiltinCustomTypes();

} // namespace we::config

#endif // WCONFIGCUSTOMBUILTINS_H