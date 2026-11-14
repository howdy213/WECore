/**
 * @file wpluginconfigwidget.cpp
 * @brief Implementation of the plugin configuration editor.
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
#include "WECore/plugin/wpluginconfigwidget.h"

#include "WECore/def/wedef.h"
#include "WECore/plugin/wpluginpackager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace we {

using namespace Consts;

WPluginConfigWidget::WPluginConfigWidget(WPluginConfigManager *manager,
                                         QWidget *parent)
    : QWidget(parent), manager_(*manager) {
    setupUi();
}

void WPluginConfigWidget::setupUi() {
    tree_ = new QTreeWidget(this);
    tree_->setColumnCount(2);
    tree_->setHeaderLabels({tr("KeyName"), tr("Path")});
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tree_->setAlternatingRowColors(true);
    tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree_->header()->setSectionResizeMode(1, QHeaderView::Stretch);

    tabs_ = new QTabWidget(this);
    setupMetaPage();

    // Raw JSON tab: the previous plain-text editor.
    detail_ = new QPlainTextEdit(this);
    detail_->setReadOnly(true);
    detail_->setPlaceholderText(tr("No configuration content."));
    rawPage_ = new QWidget(this);
    auto *rawLayout = new QVBoxLayout(rawPage_);
    rawLayout->setContentsMargins(0, 0, 0, 0);
    rawLayout->addWidget(detail_);
    tabs_->addTab(rawPage_, tr("JSON"));

    addDirBtn_ = new QPushButton(tr("New Sub-directory"), this);
    addLeafBtn_ = new QPushButton(tr("New Leaf"), this);
    deleteBtn_ = new QPushButton(tr("Delete Node"), this);
    editPathBtn_ = new QPushButton(tr("Edit Path"), this);
    editFileBtn_ = new QPushButton(tr("Edit File"), this);
    refreshBtn_ = new QPushButton(tr("Refresh"), this);
    importBtn_ = new QPushButton(tr("Import Plugin..."), this);
    exportBtn_ = new QPushButton(tr("Export Plugin..."), this);
    cancelEditBtn_ = new QPushButton(tr("Cancel"), this);
    cancelEditBtn_->setVisible(false);

    auto *btnLayout = new QHBoxLayout();
    btnLayout->addWidget(addDirBtn_);
    btnLayout->addWidget(addLeafBtn_);
    btnLayout->addWidget(deleteBtn_);
    btnLayout->addWidget(editPathBtn_);
    btnLayout->addWidget(editFileBtn_);
    btnLayout->addWidget(refreshBtn_);
    btnLayout->addWidget(importBtn_);
    btnLayout->addWidget(exportBtn_);
    btnLayout->addWidget(cancelEditBtn_);
    btnLayout->addStretch();

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(tree_, 2);
    mainLayout->addLayout(btnLayout);
    mainLayout->addWidget(tabs_, 3);

    connect(addDirBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onAddDirectory);
    connect(addLeafBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onAddLeaf);
    connect(deleteBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onDeleteNode);
    connect(editPathBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onEditPath);
    connect(editFileBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onEditFile);
    connect(refreshBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onRefresh);
    connect(importBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onImportPlugin);
    connect(exportBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onExportPlugin);
    connect(cancelEditBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onCancelEdit);
    connect(tree_, &QTreeWidget::currentItemChanged, this,
            &WPluginConfigWidget::onCurrentItemChanged);
}

void WPluginConfigWidget::setupMetaPage() {
    metaPage_ = new QWidget(this);
    auto *pageLayout = new QVBoxLayout(metaPage_);

    statusLabel_ = new QLabel(metaPage_);
    statusLabel_->setWordWrap(true);
    statusLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pageLayout->addWidget(statusLabel_);

    metaHint_ = new QLabel(metaPage_);
    metaHint_->setWordWrap(true);
    metaHint_->setText(
        tr("Select a plugin leaf node to edit its metadata."));
    pageLayout->addWidget(metaHint_);

    formHost_ = new QWidget;
    formLayout_ = new QFormLayout(formHost_);
    formLayout_->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    formLayout_->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    formLayout_->setContentsMargins(4, 4, 4, 4);

    formScroll_ = new QScrollArea(metaPage_);
    formScroll_->setWidgetResizable(true);
    formScroll_->setWidget(formHost_);
    formScroll_->setMinimumHeight(240);
    pageLayout->addWidget(formScroll_, 1);

    auto *btnRow = new QHBoxLayout();
    applyMetaBtn_ = new QPushButton(tr("Apply"), metaPage_);
    reloadMetaBtn_ = new QPushButton(tr("Reload"), metaPage_);
    btnRow->addWidget(applyMetaBtn_);
    btnRow->addWidget(reloadMetaBtn_);
    btnRow->addStretch();
    pageLayout->addLayout(btnRow);

    connect(applyMetaBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onApplyMetadata);
    connect(reloadMetaBtn_, &QPushButton::clicked, this,
            &WPluginConfigWidget::onReloadMetadata);

    tabs_->addTab(metaPage_, tr("Metadata"));
}

void WPluginConfigWidget::setRootJsonPath(const QString &path) {
    if (manager_.loadFromFile(path)) {
        rebuildTreeFromManager();
        return;
    }

    const QMessageBox::StandardButton ret = QMessageBox::question(
        this, tr("Configuration File Error"),
        tr("Cannot load the root configuration file: %1\nRecreate it as an "
           "empty configuration?")
            .arg(path),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (ret != QMessageBox::Yes)
        return;

    const QFileInfo fileInfo(path);
    QDir().mkpath(fileInfo.absolutePath());

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                   QIODevice::Text)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("Cannot create the root configuration file: %1")
                                 .arg(path));
        return;
    }
    QJsonObject rootObj;
    rootObj[Plugins::Plugins] = QJsonObject();
    file.write(QJsonDocument(rootObj).toJson(QJsonDocument::Indented));
    file.close();

    if (manager_.loadFromFile(path)) {
        rebuildTreeFromManager();
    } else {
        QMessageBox::warning(
            this, tr("Error"),
            tr("The root configuration file still cannot be loaded after "
               "recreating it. Check its permissions or content."));
    }
}

QString WPluginConfigWidget::rootJsonPath() const {
    return manager_.rootJsonPath();
}

void WPluginConfigWidget::refreshTree() {
    // Capture the selection before the manager drops its node tree, otherwise
    // the pointer read back from the item would already be dangling.
    QString keep;
    if (WPluginTreeNode *node = selectedNode())
        keep = node->absolutePath;
    if (manager_.refresh())
        rebuildTreeFromManager(keep);
}

QString WPluginConfigWidget::filePathForNode(WPluginTreeNode *node) const {
    if (!node)
        return QString();
    if (node == manager_.rootNode())
        return manager_.rootJsonPath();
    return node->absolutePath;
}

void WPluginConfigWidget::setSelectionMode(bool enable) {
    selectionMode_ = enable;
    addDirBtn_->setEnabled(!enable);
    addLeafBtn_->setEnabled(!enable);
    deleteBtn_->setEnabled(!enable);
    editPathBtn_->setEnabled(!enable);
    editFileBtn_->setEnabled(!enable);
    refreshBtn_->setEnabled(!enable);
    importBtn_->setEnabled(!enable);
    exportBtn_->setEnabled(!enable);
    applyMetaBtn_->setEnabled(!enable);
    reloadMetaBtn_->setEnabled(!enable);
}

bool WPluginConfigWidget::isSelectionMode() const { return selectionMode_; }

WPluginTreeNode *WPluginConfigWidget::selectedNode() const {
    QTreeWidgetItem *item = tree_->currentItem();
    if (!item)
        return nullptr;
    return nodeFromItem(item);
}

WPluginTreeNode *WPluginConfigWidget::selectedParentNode() const {
    WPluginTreeNode *node = selectedNode();
    if (!node)
        return nullptr;
    if (node == manager_.rootNode())
        return nullptr; // The root itself may act as a parent.
    if (node->isContainer)
        return node;
    return node->parent == manager_.rootNode() ? nullptr : node->parent;
}

void WPluginConfigWidget::rebuildTreeFromManager(const QString &preferredPath) {
    // The manager rebuilt its node tree, so any pointer kept from before is
    // dangling; reset the detail panes until a node is selected below.
    metaNode_ = nullptr;
    clearMetaForm();
    if (statusLabel_)
        statusLabel_->clear();
    if (metaHint_)
        metaHint_->setText(
            tr("Select a plugin leaf node to edit its metadata."));
    detail_->clear();

    tree_->clear();

    // The root item stands for the root configuration file itself.
    auto *rootItem = new QTreeWidgetItem();
    rootItem->setText(0, tr("Root"));
    rootItem->setText(1, manager_.rootJsonPath());
    rootItem->setData(
        0, Qt::UserRole,
        QVariant::fromValue(reinterpret_cast<quintptr>(manager_.rootNode())));
    tree_->addTopLevelItem(rootItem);

    for (WPluginTreeNode *node : manager_.topLevelNodes())
        createItemForNode(node, rootItem);
    tree_->expandAll();

    // Restore the previous selection when it still exists; otherwise open on the
    // first plugin leaf so the metadata form is populated straight away.
    if (!preferredPath.isEmpty())
        selectNodeByPath(preferredPath);
    if (!tree_->currentItem()) {
        QTreeWidgetItemIterator it(tree_);
        while (*it) {
            if (isPluginLeaf(nodeFromItem(*it))) {
                tree_->setCurrentItem(*it);
                break;
            }
            ++it;
        }
    }
}

QTreeWidgetItem *
WPluginConfigWidget::createItemForNode(WPluginTreeNode *node,
                                       QTreeWidgetItem *parentItem) {
    auto *item = new QTreeWidgetItem();
    item->setText(0, node->key);
    item->setText(1, node->path);
    item->setData(0, Qt::UserRole,
                  QVariant::fromValue(reinterpret_cast<quintptr>(node)));

    if (parentItem)
        parentItem->addChild(item);
    else
        tree_->addTopLevelItem(item);

    for (WPluginTreeNode *child : std::as_const(node->children))
        createItemForNode(child, item);
    return item;
}

WPluginTreeNode *WPluginConfigWidget::nodeFromItem(QTreeWidgetItem *item) const {
    if (!item)
        return nullptr;
    return reinterpret_cast<WPluginTreeNode *>(
        item->data(0, Qt::UserRole).value<quintptr>());
}

void WPluginConfigWidget::updateDetailForNode(WPluginTreeNode *node) {
    detail_->setPlainText(manager_.readFileContent(node));
    rebuildMetaForm(node);
    // A leaf edits its metadata in the form; anything else is JSON only.
    if (tabs_ && metaPage_ && rawPage_)
        tabs_->setCurrentWidget(isPluginLeaf(node) ? metaPage_ : rawPage_);
}

void WPluginConfigWidget::selectNodeByPath(const QString &absolutePath) {
    const QString target = QDir::cleanPath(absolutePath);
    QTreeWidgetItemIterator it(tree_);
    while (*it) {
        WPluginTreeNode *node = nodeFromItem(*it);
        if (node && !node->absolutePath.isEmpty() &&
            QDir::cleanPath(node->absolutePath) == target) {
            tree_->setCurrentItem(*it);
            return;
        }
        ++it;
    }
}

// Metadata form

bool WPluginConfigWidget::isPluginLeaf(WPluginTreeNode *node) const {
    return node && node != manager_.rootNode() && !node->isContainer;
}

QJsonObject WPluginConfigWidget::readNodeJson(WPluginTreeNode *node) const {
    const QString path = filePathForNode(node);
    if (path.isEmpty())
        return QJsonObject();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QJsonObject();
    const QByteArray content = file.readAll();
    file.close();
    return QJsonDocument::fromJson(content).object();
}

void WPluginConfigWidget::clearMetaForm() {
    fieldEditors_.clear();
    fieldTypes_.clear();
    // removeRow() deletes the label and the field widget along with the row.
    while (formLayout_ && formLayout_->rowCount() > 0)
        formLayout_->removeRow(0);
}

QWidget *WPluginConfigWidget::createEditor(const WPluginMetaField &field,
                                           const QVariant &value) {
    QWidget *editor = nullptr;
    switch (field.type) {
    case WPluginMetaType::Bool: {
        auto *box = new QCheckBox(formHost_);
        box->setChecked(value.toBool());
        editor = box;
        break;
    }
    case WPluginMetaType::Int: {
        auto *spin = new QSpinBox(formHost_);
        spin->setRange(-1000000000, 1000000000);
        spin->setValue(value.toInt());
        editor = spin;
        break;
    }
    case WPluginMetaType::Double: {
        auto *spin = new QDoubleSpinBox(formHost_);
        spin->setRange(-1e12, 1e12);
        spin->setDecimals(3);
        spin->setValue(value.toDouble());
        editor = spin;
        break;
    }
    case WPluginMetaType::Text: {
        auto *text = new QPlainTextEdit(formHost_);
        text->setPlainText(value.toString());
        text->setMaximumHeight(80);
        editor = text;
        break;
    }
    case WPluginMetaType::StringList: {
        auto *line = new QLineEdit(formHost_);
        line->setText(value.toStringList().join(QStringLiteral(", ")));
        line->setPlaceholderText(tr("Comma separated list"));
        editor = line;
        break;
    }
    case WPluginMetaType::Enum: {
        auto *combo = new QComboBox(formHost_);
        combo->addItems(field.options);
        combo->setCurrentText(value.toString());
        editor = combo;
        break;
    }
    case WPluginMetaType::Path:
    case WPluginMetaType::String:
    default: {
        auto *line = new QLineEdit(formHost_);
        line->setText(value.toString());
        editor = line;
        break;
    }
    }
    return editor;
}

QVariant WPluginConfigWidget::editorValue(QWidget *editor,
                                          WPluginMetaType type) const {
    if (!editor)
        return QVariant();
    switch (type) {
    case WPluginMetaType::Bool:
        if (auto *box = qobject_cast<QCheckBox *>(editor))
            return box->isChecked();
        break;
    case WPluginMetaType::Int:
        if (auto *spin = qobject_cast<QSpinBox *>(editor))
            return spin->value();
        break;
    case WPluginMetaType::Double:
        if (auto *spin = qobject_cast<QDoubleSpinBox *>(editor))
            return spin->value();
        break;
    case WPluginMetaType::Text:
        if (auto *text = qobject_cast<QPlainTextEdit *>(editor))
            return text->toPlainText();
        break;
    case WPluginMetaType::StringList:
        if (auto *line = qobject_cast<QLineEdit *>(editor)) {
            QStringList list;
            const QStringList parts =
                line->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (const QString &part : parts)
                list.append(part.trimmed());
            return list;
        }
        break;
    case WPluginMetaType::Enum:
        if (auto *combo = qobject_cast<QComboBox *>(editor))
            return combo->currentText();
        break;
    case WPluginMetaType::Path:
    case WPluginMetaType::String:
    default:
        if (auto *line = qobject_cast<QLineEdit *>(editor))
            return line->text();
        break;
    }
    return QVariant();
}

void WPluginConfigWidget::rebuildMetaForm(WPluginTreeNode *node) {
    metaNode_ = node;
    clearMetaForm();

    if (!isPluginLeaf(node)) {
        statusLabel_->clear();
        metaHint_->setText(
            tr("Select a plugin leaf node to edit its metadata."));
        applyMetaBtn_->setEnabled(false);
        reloadMetaBtn_->setEnabled(false);
        return;
    }

    metaHint_->clear();
    applyMetaBtn_->setEnabled(!selectionMode_);
    reloadMetaBtn_->setEnabled(!selectionMode_);

    const QJsonObject obj = readNodeJson(node);

    // Short status summary derived from the current metadata.
    const QString backend =
        obj.value(QLatin1String(Plugin::Type)).toString();
    const bool enabled = obj.contains(QLatin1String(Plugin::Enabled))
                             ? obj.value(QLatin1String(Plugin::Enabled)).toBool()
                             : true;
    const bool mainWidget =
        obj.value(QLatin1String(Plugin::MainWidget)).toBool();
    statusLabel_->setText(
        tr("Backend: %1    Enabled: %2    Main widget: %3")
            .arg(backend.isEmpty() ? tr("(unknown)") : backend,
                 enabled ? tr("Yes") : tr("No"),
                 mainWidget ? tr("Yes") : tr("No")));

    // The schema fields first; advanced ones are grouped at the bottom.
    QList<WPluginMetaField> normal;
    QList<WPluginMetaField> advanced;
    const QList<WPluginMetaField> schemaFields =
        WPluginMetaSchema::instance()->fields();
    for (const WPluginMetaField &field : schemaFields) {
        if (field.advanced)
            advanced.append(field);
        else
            normal.append(field);
    }

    QSet<QString> known;
    auto addRow = [this, &obj, &known](const WPluginMetaField &field) {
        known.insert(field.key);
        const QVariant value = obj.contains(field.key)
                                   ? obj.value(field.key).toVariant()
                                   : field.defaultValue;
        QWidget *editor = createEditor(field, value);
        if (editor) {
            if (!field.description.isEmpty())
                editor->setToolTip(field.description);
            if (field.readOnly)
                editor->setEnabled(false);
        }
        formLayout_->addRow(field.displayName, editor);
        fieldEditors_.insert(field.key, editor);
        fieldTypes_.insert(field.key, field.type);
    };

    for (const WPluginMetaField &field : std::as_const(normal))
        addRow(field);

    if (!advanced.isEmpty()) {
        auto *header = new QLabel(tr("Advanced"), formHost_);
        QFont headerFont = header->font();
        headerFont.setBold(true);
        header->setFont(headerFont);
        formLayout_->addRow(header);
        for (const WPluginMetaField &field : std::as_const(advanced))
            addRow(field);
    }

    // Keys the schema does not describe stay visible as generic fields.
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        if (known.contains(it.key()))
            continue;
        WPluginMetaField field;
        field.key = it.key();
        field.displayName = it.key();
        field.description = tr("Not described by the schema.");
        switch (it.value().type()) {
        case QJsonValue::Bool:
            field.type = WPluginMetaType::Bool;
            break;
        case QJsonValue::Double:
            field.type = WPluginMetaType::Double;
            break;
        case QJsonValue::Array:
            field.type = WPluginMetaType::StringList;
            break;
        case QJsonValue::Object:
            field.type = WPluginMetaType::Text;
            break;
        default:
            field.type = WPluginMetaType::String;
            break;
        }
        addRow(field);
    }

    // A rebuilt form inherits the previous scroll offset (and focus can pull it
    // toward the last edited field); always start at the top so the primary
    // fields such as Name and Enabled are visible.
    auto scrollToTop = [this] {
        if (formScroll_)
            formScroll_->verticalScrollBar()->setValue(0);
    };
    scrollToTop();
    QTimer::singleShot(0, formScroll_, scrollToTop);
}

bool WPluginConfigWidget::applyMetadata() {
    if (!isPluginLeaf(metaNode_))
        return false;

    const QString path = filePathForNode(metaNode_);
    if (path.isEmpty())
        return false;

    QJsonObject obj = readNodeJson(metaNode_);
    for (auto it = fieldEditors_.constBegin(); it != fieldEditors_.constEnd();
         ++it) {
        const QString key = it.key();
        const WPluginMetaType type = fieldTypes_.value(key);
        const QVariant value = editorValue(it.value(), type);
        switch (type) {
        case WPluginMetaType::Bool:
            obj.insert(key, value.toBool());
            break;
        case WPluginMetaType::Int:
            obj.insert(key, value.toInt());
            break;
        case WPluginMetaType::Double:
            obj.insert(key, value.toDouble());
            break;
        case WPluginMetaType::StringList: {
            QJsonArray array;
            const QStringList list = value.toStringList();
            for (const QString &entry : list)
                array.append(entry);
            obj.insert(key, array);
            break;
        }
        case WPluginMetaType::Enum:
        case WPluginMetaType::Path:
        case WPluginMetaType::Text:
        case WPluginMetaType::String:
        default:
            obj.insert(key, value.toString());
            break;
        }
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                   QIODevice::Text)) {
        QMessageBox::warning(this, tr("Error"),
                             tr("Cannot write the file: %1").arg(path));
        return false;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    file.close();

    // Rebuilding invalidates the node pointers; re-select the saved file.
    metaNode_ = nullptr;
    if (manager_.refresh())
        rebuildTreeFromManager(path);
    return true;
}

// Tree editing

WPluginTreeNode *WPluginConfigWidget::parentForNewNode() const {
    QTreeWidgetItem *currentItem = tree_->currentItem();
    if (!currentItem)
        return nullptr;
    WPluginTreeNode *node = nodeFromItem(currentItem);
    if (!node || node == manager_.rootNode())
        return nullptr; // The root item adds to the root file.
    if (node->isContainer)
        return node;
    return (node->parent == manager_.rootNode()) ? nullptr : node->parent;
}

QString WPluginConfigWidget::absolutePathForNewNode(WPluginTreeNode *parent,
                                                    const QString &path) const {
    if (QDir::isAbsolutePath(path))
        return QDir::cleanPath(path);

    const QString baseDir = parent
                                ? QFileInfo(parent->absolutePath).absolutePath()
                                : QFileInfo(manager_.rootJsonPath())
                                      .absolutePath();
    return QDir(baseDir).filePath(path);
}

void WPluginConfigWidget::enterEditMode(WPluginTreeNode *node,
                                        const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QMessageBox::StandardButton ret = QMessageBox::question(
            this, tr("File Not Found"),
            tr("File %1 does not exist. Create it?").arg(filePath),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ret != QMessageBox::Yes)
            return;

        const QFileInfo fi(filePath);
        QDir().mkpath(fi.absolutePath());

        QFile createFile(filePath);
        if (!createFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("Error"),
                                 tr("Cannot create the file: %1").arg(filePath));
            return;
        }
        createFile.write("{}"); // Start from an empty JSON object.
        createFile.close();
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(
                this, tr("Error"),
                tr("Still cannot open the file after creating it: %1")
                    .arg(filePath));
            return;
        }
    }

    editing_ = true;
    editingNode_ = node;
    editingFilePath_ = filePath;

    detail_->setPlainText(QString::fromUtf8(file.readAll()));
    file.close();

    detail_->setReadOnly(false);
    editFileBtn_->setText(tr("Save"));

    addDirBtn_->setEnabled(false);
    addLeafBtn_->setEnabled(false);
    deleteBtn_->setEnabled(false);
    editPathBtn_->setEnabled(false);
    refreshBtn_->setEnabled(false);
    importBtn_->setEnabled(false);
    exportBtn_->setEnabled(false);
    applyMetaBtn_->setEnabled(false);
    reloadMetaBtn_->setEnabled(false);
    cancelEditBtn_->setVisible(true);
    tabs_->setCurrentWidget(rawPage_);
    tree_->setEnabled(false);
}

void WPluginConfigWidget::exitEditMode(bool save) {
    detail_->setReadOnly(true);
    detail_->clear();
    editing_ = false;
    editingNode_ = nullptr;
    editingFilePath_.clear();
    editFileBtn_->setText(tr("Edit File"));

    addDirBtn_->setEnabled(true);
    addLeafBtn_->setEnabled(true);
    deleteBtn_->setEnabled(true);
    editPathBtn_->setEnabled(true);
    refreshBtn_->setEnabled(true);
    importBtn_->setEnabled(true);
    exportBtn_->setEnabled(true);
    applyMetaBtn_->setEnabled(true);
    reloadMetaBtn_->setEnabled(true);
    cancelEditBtn_->setVisible(false);
    tree_->setEnabled(true);

    if (save) {
        metaNode_ = nullptr;
        refreshTree();
        return;
    }
    if (WPluginTreeNode *node = selectedNode())
        updateDetailForNode(node);
}

void WPluginConfigWidget::onAddDirectory() {
    WPluginTreeNode *parent = parentForNewNode();

    bool ok = false;
    const QString key =
        QInputDialog::getText(this, tr("New Sub-directory"), tr("KeyName:"),
                              QLineEdit::Normal, QString(), &ok);
    if (!ok || key.isEmpty())
        return;

    const QString path = QInputDialog::getText(
        this, tr("New Sub-directory"), tr("Path (relative or absolute):"),
        QLineEdit::Normal, QString(), &ok);
    if (!ok || path.isEmpty())
        return;

    const QString absPath = absolutePathForNewNode(parent, path);

    if (!QFileInfo::exists(absPath)) {
        const QFileInfo fileInfo(absPath);
        QDir().mkpath(fileInfo.absolutePath());

        QFile file(absPath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                       QIODevice::Text)) {
            QMessageBox::warning(this, tr("Error"),
                                 tr("Cannot create the file: %1").arg(absPath));
            return;
        }
        QJsonObject containerObj;
        containerObj[Plugins::Plugins] = QJsonObject();
        file.write(QJsonDocument(containerObj).toJson(QJsonDocument::Indented));
        file.close();
    }

    if (manager_.addNode(parent, key, path)) {
        rebuildTreeFromManager();
    } else {
        QMessageBox::warning(
            this, tr("Error"),
            tr("Failed to add the node. The KeyName may already exist, or the "
               "parent configuration file is not writable."));
    }
}

void WPluginConfigWidget::onAddLeaf() {
    WPluginTreeNode *parent = parentForNewNode();

    bool ok = false;
    const QString key =
        QInputDialog::getText(this, tr("New Leaf"), tr("KeyName:"),
                              QLineEdit::Normal, QString(), &ok);
    if (!ok || key.isEmpty())
        return;

    const QString path = QInputDialog::getText(
        this, tr("New Leaf"), tr("Path (relative or absolute):"),
        QLineEdit::Normal, QString(), &ok);
    if (!ok || path.isEmpty())
        return;

    const QString absPath = absolutePathForNewNode(parent, path);

    if (!QFileInfo::exists(absPath)) {
        const QFileInfo fileInfo(absPath);
        QDir().mkpath(fileInfo.absolutePath());

        QFile file(absPath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                       QIODevice::Text)) {
            QMessageBox::warning(this, tr("Error"),
                                 tr("Cannot create the file: %1").arg(absPath));
            return;
        }
        QJsonObject pluginObj;
        pluginObj[Plugin::RelativePath] = ""; // Placeholder, editable later.
        file.write(QJsonDocument(pluginObj).toJson(QJsonDocument::Indented));
        file.close();
    }

    if (manager_.addNode(parent, key, path)) {
        rebuildTreeFromManager();
    } else {
        QMessageBox::warning(
            this, tr("Error"),
            tr("Failed to add the node. The KeyName may already exist, or the "
               "parent configuration file is not writable."));
    }
}

void WPluginConfigWidget::onDeleteNode() {
    WPluginTreeNode *node = selectedNode();
    if (!node || node == manager_.rootNode()) {
        QMessageBox::information(this, tr("Notice"),
                                 tr("Select a node to delete first."));
        return;
    }

    const QString msg =
        node->isContainer
            ? tr("Node '%1' is a container node; its child nodes will no "
                 "longer be listed (the file itself is not deleted).\n"
                 "Delete it?")
                  .arg(node->key)
            : tr("Delete leaf node '%1'?").arg(node->key);

    if (QMessageBox::question(this, tr("Confirm Deletion"), msg) !=
        QMessageBox::Yes)
        return;

    if (manager_.removeNode(node)) {
        rebuildTreeFromManager();
    } else {
        QMessageBox::warning(this, tr("Error"), tr("Failed to delete."));
    }
}

void WPluginConfigWidget::onEditPath() {
    WPluginTreeNode *node = selectedNode();
    if (!node || node == manager_.rootNode()) {
        QMessageBox::information(this, tr("Notice"),
                                 tr("Select a node to modify first."));
        return;
    }

    bool ok = false;
    const QString newPath = QInputDialog::getText(
        this, tr("Edit Path"), tr("Path:"), QLineEdit::Normal, node->path, &ok);
    if (!ok || newPath.isEmpty())
        return;

    if (manager_.setNodePath(node, newPath)) {
        rebuildTreeFromManager();
    } else {
        QMessageBox::warning(this, tr("Error"), tr("Failed to update the path."));
    }
}

void WPluginConfigWidget::onEditFile() {
    if (!editing_) {
        WPluginTreeNode *node = selectedNode();
        if (!node) {
            QMessageBox::information(this, tr("Notice"),
                                     tr("Select a node to edit first."));
            return;
        }
        const QString filePath = filePathForNode(node);
        if (filePath.isEmpty()) {
            QMessageBox::warning(this, tr("Error"),
                                 tr("The node has no associated file path."));
            return;
        }
        enterEditMode(node, filePath);
        return;
    }

    // Already editing: this click saves the content back to disk.
    if (!editingNode_)
        return;
    const QString newContent = detail_->toPlainText();
    QFile file(editingFilePath_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate |
                   QIODevice::Text)) {
        QMessageBox::warning(
            this, tr("Error"),
            tr("Cannot write the file: %1").arg(editingFilePath_));
        return;
    }
    file.write(newContent.toUtf8());
    file.close();
    exitEditMode(true);
}

void WPluginConfigWidget::onCancelEdit() {
    if (editing_)
        exitEditMode(false);
}

void WPluginConfigWidget::onRefresh() { refreshTree(); }

void WPluginConfigWidget::onImportPlugin() {
    const QString zipFile = QFileDialog::getOpenFileName(
        this, tr("Import Plugin"), QString(), tr("Plugin bundle (*.zip)"));
    if (zipFile.isEmpty())
        return;

    // Plugins live next to the plugin list file the scanner reads.
    const QString pluginsDir =
        QFileInfo(manager_.rootJsonPath()).absolutePath();

    // Preflight: show the manifest, conflicts and missing dependencies before
    // anything is written; the import only runs after the user confirms.
    const WPluginPackager::Result preview =
        WPluginPackager::inspectArchive(zipFile, pluginsDir);
    if (!preview.ok) {
        QMessageBox::warning(
            this, tr("Import Failed"),
            tr("Cannot read the bundle:\n%1").arg(preview.error));
        return;
    }

    QString text = tr("Packages: %1")
                       .arg(preview.entries.join(QStringLiteral(", ")));
    if (!preview.conflicts.isEmpty()) {
        text += QStringLiteral("\n\n") +
                tr("Already installed: %1\n"
                   "Choose Yes to replace them.")
                    .arg(preview.conflicts.join(QStringLiteral(", ")));
    }
    if (!preview.missingDependencies.isEmpty()) {
        text += QStringLiteral("\n\n") +
                tr("Missing dependencies: %1")
                    .arg(preview.missingDependencies.join(QStringLiteral(", ")));
    }
    if (!preview.warnings.isEmpty()) {
        text += QStringLiteral("\n\n") +
                tr("Warnings:\n%1")
                    .arg(preview.warnings.join(QStringLiteral("\n")));
    }

    const QMessageBox::StandardButtons buttons =
        preview.conflicts.isEmpty() ? (QMessageBox::Ok | QMessageBox::Cancel)
                                    : (QMessageBox::Yes | QMessageBox::Cancel);
    QMessageBox box(QMessageBox::Question, tr("Import Plugin"), text, buttons,
                    this);
    box.setDefaultButton(preview.conflicts.isEmpty() ? QMessageBox::Ok
                                                     : QMessageBox::Cancel);
    const int answer = box.exec();
    if (preview.conflicts.isEmpty()) {
        if (answer != QMessageBox::Ok)
            return;
    } else if (answer != QMessageBox::Yes) {
        return;
    }

    WPluginPackager::ImportOptions options;
    options.overwrite = !preview.conflicts.isEmpty();
    const WPluginPackager::Result result =
        WPluginPackager::importPlugin(zipFile, pluginsDir, options);
    if (!result.ok) {
        QMessageBox::warning(
            this, tr("Import Failed"),
            tr("Cannot import the archive:\n%1").arg(result.error));
        return;
    }

    metaNode_ = nullptr;
    refreshTree();

    const QString plugins = result.plugins.isEmpty()
                                ? tr("(no plugin found)")
                                : result.plugins.join(QStringLiteral(", "));
    QString report = tr("Imported into %1.\nPlugins: %2").arg(pluginsDir, plugins);
    if (!result.warnings.isEmpty()) {
        report += QStringLiteral("\n\n") +
                  tr("Warnings:\n%1").arg(result.warnings.join(QStringLiteral("\n")));
    }
    QMessageBox::information(this, tr("Import Finished"), report);
}

void WPluginConfigWidget::onExportPlugin() {
    // Default to the folder of the selected node; fall back to the plugins root.
    QString defaultDir;
    if (WPluginTreeNode *node = selectedNode()) {
        const QString path = filePathForNode(node);
        if (!path.isEmpty())
            defaultDir = QFileInfo(path).absolutePath();
    }
    if (defaultDir.isEmpty())
        defaultDir = QFileInfo(manager_.rootJsonPath()).absolutePath();

    const QString pluginDir = QFileDialog::getExistingDirectory(
        this, tr("Select Plugin Folder to Export"), defaultDir);
    if (pluginDir.isEmpty())
        return;

    // A folder below the plugins directory is exported as a bundle carrying
    // its manifest and dependency closure; anything else keeps the plain form.
    const QString pluginsDir = QFileInfo(manager_.rootJsonPath()).absolutePath();
    const QDir root(pluginsDir);
    const QString relative = root.relativeFilePath(pluginDir).replace(
        QLatin1Char('\\'), QLatin1Char('/'));
    const QString topFolder = relative.section(QLatin1Char('/'), 0, 0);
    const bool insidePlugins =
        !relative.isEmpty() && topFolder != QStringLiteral(".") &&
        topFolder != QStringLiteral("..") && !QDir::isAbsolutePath(relative);

    const QString suggested =
        insidePlugins
            ? root.filePath(topFolder + QStringLiteral(".zip"))
            : WPluginPackager::suggestedArchivePath(pluginDir);
    const QString zipFile = QFileDialog::getSaveFileName(
        this, tr("Export Plugin"), suggested, tr("Plugin bundle (*.zip)"));
    if (zipFile.isEmpty())
        return;

    const WPluginPackager::Result result =
        insidePlugins
            ? WPluginPackager::exportBundle(pluginsDir,
                                            QStringList() << topFolder, zipFile,
                                            true)
            : WPluginPackager::exportPlugin(pluginDir, zipFile);
    if (!result.ok) {
        QMessageBox::warning(
            this, tr("Export Failed"),
            tr("Cannot export the plugin:\n%1").arg(result.error));
        return;
    }

    QString report = tr("Exported %1 to\n%2").arg(pluginDir, zipFile);
    if (!result.entries.isEmpty()) {
        report += QStringLiteral("\n\n") +
                  tr("Packages: %1")
                      .arg(result.entries.join(QStringLiteral(", ")));
    }
    QMessageBox::information(this, tr("Export Finished"), report);
}

void WPluginConfigWidget::onApplyMetadata() {
    if (applyMetadata()) {
        metaHint_->setText(tr("Saved."));
    }
}

void WPluginConfigWidget::onReloadMetadata() {
    WPluginTreeNode *node = selectedNode();
    if (node)
        updateDetailForNode(node);
}

void WPluginConfigWidget::onCurrentItemChanged(QTreeWidgetItem *current,
                                               QTreeWidgetItem *previous) {
    Q_UNUSED(previous)
    if (!current)
        return;
    WPluginTreeNode *node = nodeFromItem(current);
    if (!node)
        return;

    emit nodeSelected(node);
    if (!selectionMode_ && !editing_)
        updateDetailForNode(node);
}

} // namespace we
