/**
 * @file wpluginconfigwidget.h
 * @brief Editor widget for the plugin configuration tree.
 *
 * Shows the tree built by WPluginConfigManager and lets the user create,
 * rename, delete and edit entries. In selection mode the editing controls are
 * disabled and the widget only reports the picked node through its signals.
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
#ifndef WPLUGINCONFIGWIDGET_H
#define WPLUGINCONFIGWIDGET_H

#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QWidget>

#include "WECore/plugin/wpluginconfigmanager.h"
#include "WECore/plugin/wpluginmetaschema.h"

class QFormLayout;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QTabWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QWidget;

namespace we {

/**
 * @brief Editor for the plugin configuration files.
 *
 * The manager is borrowed, not owned; it must outlive this widget.
 *
 * The right hand side has two tabs. The "Metadata" tab renders one labelled
 * control per key of WPluginMetaSchema, so keys that are missing from the file
 * are still shown (with their default) instead of being invisible, and any key
 * the schema does not know is appended as an editable field. The "JSON" tab
 * keeps the previous raw text editor for advanced cases.
 */
class WE_EXPORT WPluginConfigWidget : public QWidget {
    Q_OBJECT

public:
    explicit WPluginConfigWidget(WPluginConfigManager *manager,
                                 QWidget *parent = nullptr);

    /// Loads @p path into the manager, offering to recreate a broken file.
    void setRootJsonPath(const QString &path);
    QString rootJsonPath() const;
    /// Reloads from disk and rebuilds the tree.
    void refreshTree();
    /// File backing @p node; the root node maps to the root JSON file.
    QString filePathForNode(WPluginTreeNode *node) const;
    /// Disables the editing controls, leaving only node selection.
    void setSelectionMode(bool enable);
    bool isSelectionMode() const;

    WPluginTreeNode *selectedNode() const;
    WPluginTreeNode *selectedParentNode() const;

signals:
    void nodeSelected(we::WPluginTreeNode *node);
    void nodeDoubleClicked(we::WPluginTreeNode *node);
    void parentNodeChosen(we::WPluginTreeNode *node);

private slots:
    void onAddDirectory();
    void onAddLeaf();
    void onDeleteNode();
    void onEditPath();
    void onEditFile();
    void onCancelEdit();
    void onRefresh();
    void onImportPlugin();
    void onExportPlugin();
    void onApplyMetadata();
    void onReloadMetadata();
    void onCurrentItemChanged(QTreeWidgetItem *current,
                              QTreeWidgetItem *previous);

private:
    void setupUi();
    void setupMetaPage();
    /// Rebuilds the tree; @p preferredPath is re-selected when it still exists,
    /// otherwise the first plugin leaf is selected.
    void rebuildTreeFromManager(const QString &preferredPath = QString());
    QTreeWidgetItem *createItemForNode(WPluginTreeNode *node,
                                       QTreeWidgetItem *parentItem);
    WPluginTreeNode *nodeFromItem(QTreeWidgetItem *item) const;
    void updateDetailForNode(WPluginTreeNode *node);

    /// Rebuilds the metadata form for @p node from the schema and its file.
    void rebuildMetaForm(WPluginTreeNode *node);
    /// Clears every row of the metadata form.
    void clearMetaForm();
    /// Creates the editor for @p field, pre-set to @p value.
    QWidget *createEditor(const WPluginMetaField &field, const QVariant &value);
    /// Current value of an editor created by createEditor().
    QVariant editorValue(QWidget *editor, WPluginMetaType type) const;
    /// Reads the JSON object of the file backing @p node.
    QJsonObject readNodeJson(WPluginTreeNode *node) const;
    /// Whether @p node is a leaf plugin metadata file (not the root/container).
    bool isPluginLeaf(WPluginTreeNode *node) const;
    /// Selects the tree item whose node points at @p absolutePath, if any.
    void selectNodeByPath(const QString &absolutePath);

public:
    /// Writes the metadata form of the selected leaf back to its JSON file.
    bool applyMetadata();

private:
    WPluginTreeNode *parentForNewNode() const;
    QString absolutePathForNewNode(WPluginTreeNode *parent,
                                   const QString &path) const;
    void enterEditMode(WPluginTreeNode *node, const QString &filePath);
    void exitEditMode(bool save);

    WPluginConfigManager &manager_;
    QTreeWidget *tree_ = nullptr;
    QPlainTextEdit *detail_ = nullptr;
    QPushButton *addDirBtn_ = nullptr;
    QPushButton *addLeafBtn_ = nullptr;
    QPushButton *deleteBtn_ = nullptr;
    QPushButton *editPathBtn_ = nullptr;
    QPushButton *editFileBtn_ = nullptr;
    QPushButton *refreshBtn_ = nullptr;
    QPushButton *importBtn_ = nullptr;
    QPushButton *exportBtn_ = nullptr;
    QPushButton *cancelEditBtn_ = nullptr;
    bool selectionMode_ = false;

    // Metadata form (schema driven).
    QTabWidget *tabs_ = nullptr;
    QWidget *metaPage_ = nullptr;
    QWidget *rawPage_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QLabel *metaHint_ = nullptr;
    QScrollArea *formScroll_ = nullptr;
    QWidget *formHost_ = nullptr;
    QFormLayout *formLayout_ = nullptr;
    QPushButton *applyMetaBtn_ = nullptr;
    QPushButton *reloadMetaBtn_ = nullptr;
    QMap<QString, QWidget *> fieldEditors_;
    QMap<QString, WPluginMetaType> fieldTypes_;
    WPluginTreeNode *metaNode_ = nullptr;

    bool editing_ = false;
    QString editingFilePath_;
    WPluginTreeNode *editingNode_ = nullptr;
};

} // namespace we

#endif // WPLUGINCONFIGWIDGET_H