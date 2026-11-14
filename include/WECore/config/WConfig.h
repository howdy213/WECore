/**
 * @file WConfig.h
 * @brief Configuration object that owns a document, storage and item tree.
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
#ifndef WCONFIG_H
#define WCONFIG_H

#include "WConfigDocument.h"
#include "WConfigStorage.h"
#include "WECore/def/wedef.h"
#include <QList>
#include <QObject>
#include <QPointer>
#include <QReadWriteLock>
#include <QSettings>
#include <QStringList>
#include <QVariantMap>
#include <memory>

namespace we::config {

/**
 * @brief Thread-safe entry point for reading and writing a configuration tree.
 *
 * Owns a WConfigDocument (in-memory tree) plus one storage backend (file or
 * QSettings) chosen by initialize(). The non-Direct getters/setters take a
 * recursive read/write lock internally, so they may be called from any thread;
 * the *Direct variants assume the caller already holds the lock or runs
 * single-threaded.
 */
class WE_EXPORT WConfig : public QObject {
    Q_OBJECT
public:
    explicit WConfig(QObject *parent = nullptr);
    ~WConfig() override;

    bool initialize(const QString &configFile,
                    WConfigTemplate *configTemplate = nullptr);
    bool initialize(QSettings *settings,
                    WConfigTemplate *configTemplate = nullptr);
    /// Build the in-memory tree from a template without configuring a storage
    /// backend. Used by sub-configs that share the host's storage. A sub-config
    /// that keeps its values in a file of its own uses initialize() instead.
    bool applyTemplate(WConfigTemplate *configTemplate);
    WConfigDocument *document() const { return m_document; }

    // ---- Sub-config mounting ----
    // A sub-config contributes its own tree to `path` inside this config's tree.
    // An empty `path` merges the whole tree into the root of this config instead,
    // which keeps a flat file layout (used when the entire file is described by a
    // sub-config). Ownership of the sub stays with the caller; this config never
    // deletes it.
    // mountSubConfig() must be called BEFORE initialize(), so the host template
    // only has to declare the mount point itself (see WConfigDocument::attachMount).
    bool mountSubConfig(const QString &path, WConfig *sub);
    bool unmountSubConfig(WConfig *sub);
    QList<WConfig *> subConfigs() const;
    /// Whether this config is currently mounted into another one.
    bool isMounted() const { return !m_mountedIn.isNull(); }
    /// The config this one is mounted into, or nullptr when standalone.
    WConfig *mountedIn() const { return m_mountedIn.data(); }

    // Direct variants take no read/write lock, for callers that already hold
    // the lock or run single-threaded. Non-Direct variants acquire m_lock
    // internally and can be called directly from any thread.
    QVariant getValueDirect(const QString &path) const;
    bool setValueDirect(const QString &path, const QVariant &value,
                        bool force = false);
    QVariant getTemporaryValue(const QString &path) const;
    bool setTemporaryValue(const QString &path, const QVariant &value);
    QVariant getValue(const QString &path) const;
    bool setValue(const QString &path, const QVariant &value, bool force = false);

    // ---- Convenience / dynamic access ----
    // WMetaData-like ergonomics on top of the tree: a missing path is reported by
    // value()/contains() instead of failing, and setValue() creates the item (and
    // any missing intermediate directory) on the fly, so a plugin can add its own
    // keys at runtime without a template entry. Such runtime-created items are not
    // marked as template-provided, so they stay removable through remove().
    QVariant value(const QString &path,
                   const QVariant &fallback = QVariant()) const;
    /// Typed read of @p path; a missing path or a value that cannot be converted
    /// to T yields @p fallback. Lets a plugin read its own keys without a template.
    template <class T>
    T valueAs(const QString &path, const T &fallback = T{}) const {
        const QVariant v = getValue(path);
        if (!v.isValid() || !v.canConvert<T>())
            return fallback;
        return v.value<T>();
    }
    bool contains(const QString &path) const;
    /// Records @p value as the item's default (the value revertToDefault() and the
    /// UI reset button return to). A missing path is created on the fly, with its
    /// type inferred from @p value; the current value is left untouched. This is
    /// the per-key default of WMetaData::setDefault(), expressed on the tree.
    bool setDefault(const QString &path, const QVariant &value);
    bool hasDefault(const QString &path) const;
    QVariant defaultValue(const QString &path) const;
    /// Flat map of a directory's direct items (nested directories are included as
    /// nested maps). An empty path reads the root directory.
    QVariantMap valueMap(const QString &path) const;
    /// Direct item keys of the directory at @p path (an empty path reads the root).
    QStringList itemKeys(const QString &path) const;
    /// itemKeys() plus the names of the sub-directories, so a section can be
    /// enumerated like the flat WMetaData::keys() it replaces.
    QStringList keys(const QString &path) const;
    /// Nested snapshot of the directory at @p path. @p temporary selects the editor
    /// drafts instead of the persisted values.
    QVariantMap toMap(const QString &path, bool temporary = false) const;
    // Removes the item (or the directory, with its whole subtree) at @p path.
    // Refuses read-only items and mounted subtrees; returns false when nothing was
    // removed.
    bool remove(const QString &path);

    // ---- Runtime structure changes ----
    /// Adds the item at @p path, creating any missing intermediate directory. An
    /// item already at @p path is returned unchanged instead. The new item is not
    /// template-provided, so it stays removable through remove(). When @p info is
    /// not empty it is applied through setInfoRuntime(), so observers pick up the
    /// display name/default right away. Emits structureChanged() when created.
    WConfigDataBase *addItem(const QString &path, const QVariant &value,
                             const WConfigItemInfo &info = WConfigItemInfo());
    /// Creates the directory at @p path (and any missing parent). Fails when a data
    /// item already occupies one of the names. Emits structureChanged() when a
    /// directory was actually created.
    bool addDirectory(const QString &path);

    // ---- Batch updates ----
    /// Coalesces notifications: while an update is open, configChanged and
    /// structureChanged are queued and flushed once in endUpdate(). Nesting is
    /// allowed; only the outermost endUpdate() flushes. Use around a run of
    /// setValue()/setTemporaryValue() calls to keep a large tree from notifying
    /// the settings UI once per item.
    void beginUpdate();
    void endUpdate();

    // ---- Display filter (UI only) ----
    /// Hides a subset of the directory at @p viewerPath from the settings UI. The
    /// data itself is untouched; an empty @p viewerPath addresses the root.
    void setDisplayFilter(const QString &viewerPath, WConfigFilterMode mode,
                          const QStringList &keys);

    WConfigItemInfo getInfo(const QString &path) const;
    bool hasProperty(const QString &path, Property prop) const;
    // Set/clear a property at runtime; triggers data->setPropertyRuntime + configChanged
    bool setItemProperty(const QString &path, Property prop, bool on);
    bool setItemReadOnly(const QString &path, bool on);
    bool setItemRestartRequired(const QString &path, bool on);

    // Root document lock: used for cross-thread config item access (recursive).
    // A mounted sub-config shares its host's lock, so that locking the mount path
    // and locking the sub directly go through the same lock.
    QReadWriteLock *lock() const {
        return m_mountedIn.isNull() ? &m_lock : m_mountedIn->lock();
    }
    QSharedPointer<WConfigItemRef> createItemRef(const QString &path);
    QSharedPointer<WConfigDirRef> createDirRef(const QString &path);

    bool save();                          // writes through the configured backend (file or QSettings)
    bool saveAs(const QString &filePath); // always writes to a file
    /// Re-reads the tree from the already configured backend and emits
    /// configChanged(nullptr) to signal the whole tree was reloaded.
    bool load();
    /// Switches to a file backend at @p filePath and reloads from it, without
    /// requiring a template (handy for a plugin that just wants a JSON document,
    /// like WMetaDocument::load()).
    bool loadFromFile(const QString &filePath);
    QStringList lastSaveErrors() const;
    void resetToDefaults();

    bool hasRestartRequiredChanges() const;
    void setHasRestartRequiredChanges(bool value);

    operator QReadWriteLock *() const { return lock(); }
signals:
    /// Emitted when a single item changed. A nullptr @p data means the whole tree
    /// was reloaded (load()) or its display filtering changed, so a listener that
    /// has an open page should rebuild it instead of refreshing one item.
    void configChanged(we::config::WConfigDataBase *data);
    /// Emitted when the tree gained or lost an item/directory at runtime
    /// (addItem/addDirectory/remove). Coalesced while beginUpdate() is open.
    void structureChanged(we::config::StructureChange change, const QString &path);

private:
    /// Single funnel for configChanged, so a run of changes inside
    /// beginUpdate()/endUpdate() notifies observers only once per item.
    void emitConfigChanged(WConfigDataBase *data);
    /// Single funnel for structureChanged, with the same batching semantics.
    void emitStructureChanged(StructureChange change, const QString &path);

    /// Invoked by the host after it wrote the whole tree, for a mounted sub-config
    /// that has no storage of its own: its values were written as part of the host
    /// tree, so it only clears its restart flag here.
    void onHostSaved();

    /// Creates the item at @p path (together with any missing intermediate
    /// directory) with its type inferred from @p value, so that a setValue() on an
    /// unknown path can add a dynamic entry. Returns nullptr when a directory or a
    /// non-creatable node already occupies the path.
    WConfigDataBase *ensureItem(const QString &path, const QVariant &value,
                                bool *created = nullptr);

    /// Roots of mounted sub-configs that keep their own storage. The host's storage
    /// backend must skip these subtrees so a self-storing sub-config never ends up
    /// duplicated into the host file.
    QList<WConfigViewer *> excludedMountRoots() const;

    /// Current storage backend (file or QSettings), chosen by initialize()
    std::unique_ptr<WConfigStorage> m_storage;
    WConfigDocument *m_document = nullptr;
    bool m_hasRestartRequiredChanges;
    QStringList m_lastSaveErrors;
    mutable QReadWriteLock m_lock;

    /// Host this config is mounted into (null when standalone). Ownership of the
    /// root is implied: a mounted config's root lives in the host tree, and the
    /// host always detaches it before its own tree is destroyed.
    QPointer<WConfig> m_mountedIn;
    /// Sub-configs mounted into this host (not owned)
    QList<QPointer<WConfig>> m_subConfigs;

    /// Notification batching, see beginUpdate()/endUpdate(). m_updateDepth counts
    /// nested updates; while it is > 0 the emissions are queued in the fields below
    /// instead of being sent immediately.
    int m_updateDepth = 0;
    QList<WConfigDataBase *> m_pendingChanged;
    bool m_structurePending = false;
    StructureChange m_pendingStructure = StructureChange::ItemAdded;
    QString m_pendingStructurePath;
};

} // namespace we::config

// Lets a WConfig* be carried in a QVariant (the framework stores the global
// configuration in its shared WEBaseData container under Public::Config).
Q_DECLARE_METATYPE(we::config::WConfig *)

#endif // WCONFIG_H