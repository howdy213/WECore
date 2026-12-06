/**
 * @file WConfigCustomBuiltins.cpp
 * @brief Implementation of the built-in custom editors.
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
#include "WECore/config/WConfigCustomBuiltins.h"
#include "WECore/config/WConfigCustomType.h"
#include "WECore/config/urlschemeconfig.h"
#include <QColorDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace we::config {

WConfigPathEditor::WConfigPathEditor(QWidget *parent) : QWidget(parent) {
    m_edit = new QLineEdit(this);
    m_edit->setPlaceholderText(tr("Browse..."));
    m_edit->setClearButtonEnabled(true);
    QPushButton *browseBtn = new QPushButton(tr("..."), this);
    browseBtn->setFixedWidth(40);
    connect(browseBtn, &QPushButton::clicked, this, &WConfigPathEditor::onBrowse);
    // Manual editing should also be treated as a value change
    connect(m_edit, &QLineEdit::textChanged, this, [this](const QString &) {
        emit valueEdited();
    });

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_edit, 1);
    layout->addWidget(browseBtn);
    setLayout(layout);
}

QVariant WConfigPathEditor::editValue() const { return m_edit->text(); }

void WConfigPathEditor::setEditValue(const QVariant &v) {
    QString text = v.toString();
    if (m_edit->text() == text)
        return;
    m_edit->blockSignals(true);
    m_edit->setText(text);
    m_edit->blockSignals(false);
}

void WConfigPathEditor::setDirectoryMode(bool isDir) { m_directory = isDir; }

void WConfigPathEditor::onBrowse() {
    QString start = m_edit->text();
    QString result = m_directory
        ? QFileDialog::getExistingDirectory(this, tr("Select Directory"), start)
        : QFileDialog::getOpenFileName(this, tr("Select File"), start);
    if (result.isEmpty())
        return;
    setEditValue(result);
    emit valueEdited();
}

WConfigColorEditor::WConfigColorEditor(QWidget *parent) : QWidget(parent) {
    m_edit = new QLineEdit(this);
    m_edit->setPlaceholderText(tr("#rrggbb"));
    m_edit->setClearButtonEnabled(true);
    m_swatch = new QPushButton(this);
    m_swatch->setFixedWidth(40);
    m_swatch->setToolTip(tr("Choose a color"));
    connect(m_swatch, &QPushButton::clicked, this, &WConfigColorEditor::onPick);
    // Manual editing should also be treated as a value change
    connect(m_edit, &QLineEdit::textChanged, this, [this](const QString &) {
        updateSwatch();
        emit valueEdited();
    });

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_edit, 1);
    layout->addWidget(m_swatch);
    setLayout(layout);
}

QVariant WConfigColorEditor::editValue() const { return m_edit->text(); }

void WConfigColorEditor::setEditValue(const QVariant &v) {
    QString text = v.toString();
    if (m_edit->text() == text)
        return;
    m_edit->blockSignals(true);
    m_edit->setText(text);
    m_edit->blockSignals(false);
    updateSwatch();
}

void WConfigColorEditor::onPick() {
    const QColor current(m_edit->text());
    const QColor picked = QColorDialog::getColor(
        current.isValid() ? current : QColor(Qt::blue), this, tr("Select Color"));
    if (!picked.isValid())
        return;
    setEditValue(picked.name(QColor::HexRgb));
    emit valueEdited();
}

void WConfigColorEditor::updateSwatch() {
    // An empty or malformed value means "not set", so the swatch stays plain then
    const QColor color(m_edit->text());
    m_swatch->setStyleSheet(
        color.isValid()
            ? QStringLiteral("background-color: %1; border: 1px solid palette(mid)")
                  .arg(color.name())
            : QString());
}

WConfigLabelEditor::WConfigLabelEditor(QWidget *parent) : QWidget(parent) {
    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_label);
    setLayout(layout);
}

QVariant WConfigLabelEditor::editValue() const { return m_label->text(); }

void WConfigLabelEditor::setEditValue(const QVariant &v) { m_label->setText(v.toString()); }

WConfigDisplayEditor::WConfigDisplayEditor(QWidget *parent) : QWidget(parent) {
    // A container only: no child widget is created here. The caller fills the
    // layout through editorWidget().
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    setLayout(layout);
}

QVariant WConfigDisplayEditor::editValue() const { return QVariant(); }

void WConfigDisplayEditor::setEditValue(const QVariant &v) { Q_UNUSED(v); }

void registerBuiltinCustomTypes() {
    // Registered with the other built-in types, so no host has to do it.
    ::registerUrlSchemeConfigTypes();
    WConfigCustomTypeRegistry &reg = WConfigCustomTypeRegistry::instance();

    WConfigCustomType path;
    path.typeName = QStringLiteral("path");
    path.serialize = [](const QVariant &v) { return v.toString(); };
    path.deserialize = [](const QVariant &v) { return v.toString(); };
    path.defaultValue = QString();
    path.displayString = [](const QVariant &v) { return v.toString(); };
    path.editorFactory = [](QWidget *parent, WCustomEditorInterface **out) {
        WConfigPathEditor *editor = new WConfigPathEditor(parent);
        if (out)
            *out = editor;
        return static_cast<QWidget *>(editor);
    };
    reg.registerType(path);

    // File variant of the same browse editor: uses the existing WConfigPathEditor
    // in file mode (QFileDialog::getOpenFileName) instead of directory mode.
    WConfigCustomType file;
    file.typeName = QStringLiteral("file");
    file.serialize = [](const QVariant &v) { return v.toString(); };
    file.deserialize = [](const QVariant &v) { return v.toString(); };
    file.defaultValue = QString();
    file.displayString = [](const QVariant &v) { return v.toString(); };
    file.editorFactory = [](QWidget *parent, WCustomEditorInterface **out) {
        WConfigPathEditor *editor = new WConfigPathEditor(parent);
        editor->setDirectoryMode(false);
        if (out)
            *out = editor;
        return static_cast<QWidget *>(editor);
    };
    reg.registerType(file);

    WConfigCustomType color;
    color.typeName = QStringLiteral("color");
    color.serialize = [](const QVariant &v) { return v.toString(); };
    color.deserialize = [](const QVariant &v) { return v.toString(); };
    color.defaultValue = QString();
    color.displayString = [](const QVariant &v) { return v.toString(); };
    color.editorFactory = [](QWidget *parent, WCustomEditorInterface **out) {
        WConfigColorEditor *editor = new WConfigColorEditor(parent);
        if (out)
            *out = editor;
        return static_cast<QWidget *>(editor);
    };
    reg.registerType(color);

    // Display-only text; the item widget hides its reset/undo buttons.
    WConfigCustomType label;
    label.typeName = QStringLiteral("label");
    label.serialize = [](const QVariant &v) { return v.toString(); };
    label.deserialize = [](const QVariant &v) { return v.toString(); };
    label.defaultValue = QString();
    label.displayString = [](const QVariant &v) { return v.toString(); };
    label.suppressEditButtons = true;
    label.editorFactory = [](QWidget *parent, WCustomEditorInterface **out) {
        WConfigLabelEditor *editor = new WConfigLabelEditor(parent);
        if (out)
            *out = editor;
        return static_cast<QWidget *>(editor);
    };
    reg.registerType(label);

    // Container-only host: keeps no value and is never written to the file. The
    // caller supplies the content through the editor's editorWidget().
    WConfigCustomType display;
    display.typeName = QStringLiteral("display");
    display.serialize = [](const QVariant &v) { return v; };
    display.deserialize = [](const QVariant &v) { return v; };
    display.defaultValue = QVariant();
    display.suppressEditButtons = true;
    display.containerOnly = true;
    display.persistable = false;
    display.editorFactory = [](QWidget *parent, WCustomEditorInterface **out) {
        WConfigDisplayEditor *editor = new WConfigDisplayEditor(parent);
        if (out)
            *out = editor;
        return static_cast<QWidget *>(editor);
    };
    reg.registerType(display);
}

} // namespace we::config