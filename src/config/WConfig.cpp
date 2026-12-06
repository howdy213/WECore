/**
 * @file WConfig.cpp
 * @brief Implementation of WConfig.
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
#include "WECore/config/WConfig.h"
#include "WECore/config/WConfigDataBase.h"
#include "WECore/config/WConfigDef.h"
#include "WECore/config/WConfigDocument.h"
#include "WECore/config/WConfigRef.h"
#include "WECore/config/WConfigViewer.h"
#include <QDebug>
#include <QStringList>
#include <functional>

namespace we::config {

WConfig::WConfig(QObject *parent)
    : QObject(parent), m_document(new WConfigDocument(this)),
    m_hasRestartRequiredChanges(false), m_lock(QReadWriteLock::Recursive) {}

WConfig::~WConfig() {
    // Destroying a mounted sub-config: make the host release our root first, so
    // that it is not left dangling inside the host tree.
    if (!m_mountedIn.isNull()) {
        m_mountedIn->unmountSubConfig(this);
    }
    // Hand every mounted subtree back to its owner before our tree is destroyed
    const QList<QPointer<WConfig>> subs = m_subConfigs;
    for (const QPointer<WConfig> &sub : subs) {
        if (sub)
            unmountSubConfig(sub.data());
    }
    m_subConfigs.clear();
}

bool WConfig::initialize(const QString &configFile,
                         WConfigTemplate *configTemplate) {
    // A sub-config may own a storage of its own (its values then live in a
    // separate file) or share the host's, in which case it is mounted without
    // calling this. Both are valid, so mounted state is not rejected here.
    auto *storage = new WConfigFileStorage(configFile);
    m_storage.reset(storage);
    if (configTemplate) {
        m_document->setTemplate(configTemplate);
    }
    return storage->load(m_document, excludedMountRoots());
}

bool WConfig::initialize(QSettings* settings, WConfigTemplate* configTemplate) {
    if (!settings) return false;
    auto *storage = new WConfigSettingsStorage(settings);
    m_storage.reset(storage);
    if (configTemplate) {
        m_document->setTemplate(configTemplate);
    }
    return storage->load(m_document, excludedMountRoots());
}

bool WConfig::applyTemplate(WConfigTemplate *configTemplate) {
    if (!configTemplate)
        return false;
    if (isMounted()) {
        qWarning() << "WConfig::applyTemplate: cannot rebuild the tree of a mounted "
                      "sub-config";
        return false;
    }
    m_document->setTemplate(configTemplate);
    return true;
}

bool WConfig::mountSubConfig(const QString &path, WConfig *sub) {
    if (!sub || sub == this)
        return false;
    if (!sub->m_mountedIn.isNull()) {
        qWarning() << "WConfig::mountSubConfig: sub-config is already mounted";
        return false;
    }
    if (!m_document || !sub->m_document)
        return false;
    if (!m_document->attachMount(path, sub->m_document->root()))
        return false;

    sub->m_mountedIn = this;
    m_subConfigs.append(sub);
    return true;
}

bool WConfig::unmountSubConfig(WConfig *sub) {
    if (!sub)
        return false;
    // Compare raw pointers: `sub` may be inside its own destructor here, so it must
    // not be wrapped into a QPointer again.
    int index = -1;
    for (int i = 0; i < m_subConfigs.size(); ++i) {
        if (m_subConfigs.at(i).data() == sub) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return false;
    m_subConfigs.removeAt(index);
    if (m_document && sub->m_document)
        m_document->detachMount(sub->m_document->root());
    sub->m_mountedIn.clear();
    return true;
}

QList<WConfig *> WConfig::subConfigs() const {
    QList<WConfig *> result;
    for (const QPointer<WConfig> &sub : m_subConfigs) {
        if (sub)
            result.append(sub.data());
    }
    return result;
}

void WConfig::onHostSaved() {
    // The host wrote the whole tree, including this sub-config's items
    m_hasRestartRequiredChanges = false;
}

QList<WConfigViewer *> WConfig::excludedMountRoots() const {
    QList<WConfigViewer *> result;
    for (const QPointer<WConfig> &sub : m_subConfigs) {
        // Only a sub-config with a storage of its own owns a separate file; one
        // without a storage is written by this host, so it must stay included.
        if (!sub || !sub->m_storage || !sub->m_document)
            continue;
        result.append(sub->m_document->root());
    }
    return result;
}

QVariant WConfig::getValueDirect(const QString &path) const {
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    return data ? data->getPersistent() : QVariant();
}

bool WConfig::setValueDirect(const QString &path, const QVariant &value,
                             bool force) {
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    bool created = false;
    if (!data) {
        // Dynamic add: create the item (and any missing intermediate directory) so
        // a plugin can introduce its own keys at runtime without a template entry.
        data = ensureItem(path, value, &created);
        if (!data)
            return false;
    }
    if (data->hasProperty(Property::ReadOnly))
        return false;
    if (!force)
        if (data->isEffectivelyLocked())
            return false;

    // External writes trust the external value: update both the temporary value
    // (the source for display and saving) and the persistent value. Updating only
    // the persistent value would keep open settings pages showing the old value and
    // later write it back on save, overwriting the external change; writing the
    // temporary value first keeps the two consistent.
    const bool tempChanged = data->setTemporary(value);
    const bool persistChanged = data->setPersistent(value, true);
    const bool changed = tempChanged || persistChanged;
    if (changed && data->hasProperty(Property::RestartRequired)) {
        m_hasRestartRequiredChanges = true;
    }
    // Notify through the funnel so a run of writes inside beginUpdate()/endUpdate()
    // collapses into a single notification per item.
    if (changed || created)
        emitConfigChanged(data);
    return changed || created;
}

WConfigDataBase *WConfig::ensureItem(const QString &path, const QVariant &value,
                                     bool *created) {
    if (created)
        *created = false;
    if (!m_document)
        return nullptr;
    const QStringList parts = path.split("/", Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return nullptr;
    // Walk down, creating missing intermediate directories, then add the leaf item.
    WConfigViewer *current = m_document->root();
    for (int i = 0; i < parts.size() - 1; ++i) {
        WConfigViewer *next = current->findOrCreateChild(parts[i]);
        if (!next)
            return nullptr;
        current = next;
    }
    const QString key = parts.last();
    // A directory already occupies the name: an item cannot be added there.
    if (current->findChildViewer(key))
        return nullptr;
    WConfigDataBase *data = createDataFromVariant(key, value, current);
    if (!data)
        return nullptr;
    if (!current->addConfigData(data)) {
        delete data;
        return nullptr;
    }
    // A dynamically created item is not template-provided, so it stays removable.
    data->setIsFromTemplate(false);
    if (created)
        *created = true;
    return data;
}

QVariant WConfig::getTemporaryValue(const QString &path) const {
    QReadLocker locker(lock());
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    return data ? data->getTemporary() : QVariant();
}
bool WConfig::setTemporaryValue(const QString &path, const QVariant &value) {
    QWriteLocker locker(lock());
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    return data ? data->setTemporary(value) : false;
}

QVariant WConfig::getValue(const QString &path) const {
    QReadLocker locker(lock());
    return getValueDirect(path);
}
bool WConfig::setValue(const QString &path, const QVariant &value, bool force) {
    QWriteLocker locker(lock());
    return setValueDirect(path, value, force);
}

QVariant WConfig::value(const QString &path, const QVariant &fallback) const {
    const QVariant current = getValue(path);
    return current.isValid() ? current : fallback;
}

bool WConfig::contains(const QString &path) const {
    QReadLocker locker(lock());
    return m_document && m_document->root()->findConfigData(path) != nullptr;
}

QVariantMap WConfig::toMap(const QString &path, bool temporary) const {
    QReadLocker locker(lock());
    QVariantMap map;
    if (!m_document)
        return map;
    WConfigViewer *viewer = path.isEmpty()
                                ? m_document->root()
                                : m_document->root()->findChildViewer(path);
    if (!viewer)
        return map;
    // Direct items are unfolded into the map; subdirectories become nested maps so
    // the whole section reads like the flat QVariantMap a WMetaData used to hold.
    std::function<QVariantMap(WConfigViewer *)> build =
        [&build, temporary](WConfigViewer *node) -> QVariantMap {
        QVariantMap out;
        if (!node)
            return out;
        for (WConfigDataBase *data : node->allConfigData())
            out.insert(data->key(),
                       temporary ? data->getTemporary() : data->getPersistent());
        for (WConfigViewer *child : node->children())
            out.insert(child->name(), build(child));
        return out;
    };
    return build(viewer);
}

QVariantMap WConfig::valueMap(const QString &path) const {
    return toMap(path, false);
}

QStringList WConfig::itemKeys(const QString &path) const {
    QReadLocker locker(lock());
    QStringList out;
    if (!m_document)
        return out;
    WConfigViewer *viewer = path.isEmpty()
                                ? m_document->root()
                                : m_document->root()->findChildViewer(path);
    if (!viewer)
        return out;
    for (WConfigDataBase *data : viewer->allConfigData())
        out.append(data->key());
    return out;
}

QStringList WConfig::keys(const QString &path) const {
    QReadLocker locker(lock());
    QStringList out;
    if (!m_document)
        return out;
    WConfigViewer *viewer = path.isEmpty()
                                ? m_document->root()
                                : m_document->root()->findChildViewer(path);
    if (!viewer)
        return out;
    for (WConfigDataBase *data : viewer->allConfigData())
        out.append(data->key());
    for (WConfigViewer *child : viewer->children())
        out.append(child->name());
    return out;
}

bool WConfig::setDefault(const QString &path, const QVariant &value) {
    WConfigDataBase *data = nullptr;
    {
        QWriteLocker locker(lock());
        if (!m_document)
            return false;
        data = m_document->root()->findConfigData(path);
        if (!data) {
            // The item has to exist for a default to attach to it; its type is
            // inferred from the default, exactly like a template-free setValue().
            bool created = false;
            data = ensureItem(path, value, &created);
            if (!data)
                return false;
        }
        if (data->hasProperty(Property::ReadOnly))
            return false;
        WConfigItemInfo info = data->info();
        // info.defaultValue() normalises the value (e.g. LongLong -> int) the same
        // way the template path does, and revertToDefault()/the reset button read
        // the default back from here.
        info.defaultValue(value);
        data->setInfo(info);
    }
    emitConfigChanged(data);
    return true;
}

bool WConfig::hasDefault(const QString &path) const {
    QReadLocker locker(lock());
    WConfigDataBase *data =
        m_document ? m_document->root()->findConfigData(path) : nullptr;
    return data && data->info().defaultValue().isValid();
}

QVariant WConfig::defaultValue(const QString &path) const {
    QReadLocker locker(lock());
    WConfigDataBase *data =
        m_document ? m_document->root()->findConfigData(path) : nullptr;
    return data ? data->info().defaultValue() : QVariant();
}

WConfigDataBase *WConfig::addItem(const QString &path, const QVariant &value,
                                  const WConfigItemInfo &info) {
    WConfigDataBase *data = nullptr;
    bool created = false;
    {
        QWriteLocker locker(lock());
        if (!m_document)
            return nullptr;
        data = m_document->root()->findConfigData(path);
        if (data)
            return data; // already there: nothing to add
        data = ensureItem(path, value, &created);
        if (!data)
            return nullptr;
        if (!info.displayName().isEmpty() || info.defaultValue().isValid() ||
            !info.description().isEmpty())
            data->setInfoRuntime(info);
    }
    if (created)
        emitStructureChanged(StructureChange::ItemAdded, path);
    emitConfigChanged(data);
    return data;
}

bool WConfig::addDirectory(const QString &path) {
    const QStringList parts = path.split("/", Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return false;
    bool created = false;
    {
        QWriteLocker locker(lock());
        if (!m_document)
            return false;
        WConfigViewer *current = m_document->root();
        for (const QString &part : parts) {
            // An item already occupies the name: a directory cannot be created there.
            if (current->getConfigData(part))
                return false;
            WConfigViewer *next = current->findChildViewer(part);
            if (!next) {
                next = current->findOrCreateChild(part);
                if (!next)
                    return false;
                created = true;
            }
            current = next;
        }
    }
    if (created)
        emitStructureChanged(StructureChange::DirectoryAdded, path);
    return true;
}

bool WConfig::remove(const QString &path) {
    bool removedItem = false;
    bool removedDir = false;
    bool result = false;
    {
        QWriteLocker locker(lock());
        if (!m_document)
            return false;
        WConfigViewer *root = m_document->root();
        if (WConfigDataBase *data = root->findConfigData(path)) {
            if (data->hasProperty(Property::ReadOnly))
                return false;
            WConfigViewer *parent = data->parent();
            if (!parent)
                return false;
            result = parent->removeConfigData(data);
            removedItem = result;
        } else if (WConfigViewer *viewer = root->findChildViewer(path)) {
            // A mounted subtree belongs to another config: never delete it here.
            if (m_document->isMountRoot(viewer))
                return false;
            WConfigViewer *parent = viewer->parent();
            if (!parent)
                return false;
            result = parent->removeChild(viewer);
            removedDir = result;
        }
    }
    // Structurally the tree only changed when something was actually removed.
    if (removedItem)
        emitStructureChanged(StructureChange::ItemRemoved, path);
    if (removedDir)
        emitStructureChanged(StructureChange::DirectoryRemoved, path);
    return result;
}

WConfigItemInfo WConfig::getInfo(const QString &path) const {
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    return data ? data->info() : WConfigItemInfo();
}

bool WConfig::hasProperty(const QString &path, Property prop) const {
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    return data ? data->hasProperty(prop) : false;
}

bool WConfig::setItemProperty(const QString &path, Property prop, bool on) {
    QWriteLocker locker(lock());
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    if (!data)
        return false;
    // Rewrite the info directly and notify once. setPropertyRuntime() would notify
    // the item's observers on top of the configChanged() below, refreshing the item
    // widget twice for one property change.
    WConfigItemInfo info = data->info();
    if (on)
        info.addProperty(prop);
    else
        info.removeProperty(prop);
    data->setInfo(info);
    emitConfigChanged(data);
    return true;
}

bool WConfig::setItemReadOnly(const QString &path, bool on) {
    return setItemProperty(path, Property::ReadOnly, on);
}

bool WConfig::setItemRestartRequired(const QString &path, bool on) {
    return setItemProperty(path, Property::RestartRequired, on);
}

QSharedPointer<WConfigItemRef> WConfig::createItemRef(const QString &path) {
    WConfigDataBase *data = m_document->root()->findConfigData(path);
    if (!data)
        return nullptr;
    return QSharedPointer<WConfigItemRef>::create(data);
}

QSharedPointer<WConfigDirRef> WConfig::createDirRef(const QString &path) {
    WConfigViewer *viewer = m_document->root()->findChildViewer(path);
    if (!viewer)
        return nullptr;
    return QSharedPointer<WConfigDirRef>::create(viewer);
}

bool WConfig::save() {
    // A config without a storage of its own (a plain mounted sub-config) is
    // written by its host, which owns the file containing this subtree. Delegating
    // (instead of the host recursively calling sub->save()) keeps this from
    // recursing.
    if (!m_storage) {
        if (!m_mountedIn.isNull())
            return m_mountedIn->save();
        m_lastSaveErrors.clear();
        m_lastSaveErrors << tr("No storage backend is configured");
        return false;
    }

    m_lastSaveErrors.clear();
    if (!m_storage->isReady()) {
        m_lastSaveErrors << tr("No storage backend is configured");
        return false;
    }
    // Collect the items whose temporary value differs from the persisted one: these
    // are the edits this save commits. They must be gathered before the sync below,
    // otherwise modified() would already be false.
    QList<WConfigDataBase *> committed;
    std::function<void(WConfigViewer *)> collectCommitted =
        [&collectCommitted, &committed](WConfigViewer *viewer) {
            if (!viewer)
                return;
            for (WConfigDataBase *data : viewer->allConfigData()) {
                if (!data)
                    continue;
                if (data->modified())
                    committed.append(data);
                data->forEachChild([&committed](WConfigDataBase *child) {
                    if (child && child->modified())
                        committed.append(child);
                });
            }
            for (WConfigViewer *child : viewer->children())
                collectCommitted(child);
        };
    collectCommitted(m_document->root());

    // Only this config's own tree is written here; self-storing mounted subtrees
    // are excluded by the storage backend and saved by their own config below.
    if (!m_storage->save(m_document, m_lastSaveErrors, excludedMountRoots())) {
        return false;
    }
    m_document->syncToAllPersistent();
    m_hasRestartRequiredChanges = false;

    // Saving promotes the edited temporary values to persistent ones, i.e. the
    // configuration actually takes effect now. Notify listeners so plugins that
    // cache settings refresh without waiting for a restart. Emitted after the sync
    // so value()/valueAs() already return the committed values.
    for (WConfigDataBase *data : committed)
        emitConfigChanged(data);

    bool ok = true;
    for (const QPointer<WConfig> &sub : m_subConfigs) {
        if (!sub)
            continue;
        if (sub->m_storage) {
            // The sub-config owns a separate file: write it on its own.
            if (!sub->save())
                ok = false;
        } else {
            // Its values were already written as part of this tree.
            sub->onHostSaved();
        }
    }
    return ok;
}

bool WConfig::saveAs(const QString &filePath) {
    if (filePath.isEmpty())
        return false;
    m_lastSaveErrors.clear();

    // Save-as always writes to a file, regardless of whether the current backend is QSettings
    WConfigFileStorage target(filePath);
    if (!target.save(m_document, m_lastSaveErrors, excludedMountRoots())) {
        return false;
    }

    // Only switch the target path when the current backend is a file; in QSettings
    // mode save() still writes back to the original QSettings
    if (auto *fileStorage = dynamic_cast<WConfigFileStorage *>(m_storage.get())) {
        fileStorage->setFilePath(filePath);
    }

    m_document->syncToAllPersistent();
    m_hasRestartRequiredChanges = false;
    return true;
}

void WConfig::resetToDefaults() {
    WConfigTemplate *temp = m_document->configTemplate();
    if (!temp)
        return;

    // force=true: a reset overrides locks, then the template is re-applied.
    // clearViewer() clears the content of this tree; for a mounted sub-config the
    // root itself is the mount point and is deliberately kept in place.
    QWriteLocker locker(lock());
    m_document->clearViewer(m_document->root(), true);
    temp->applyTo(m_document->root());
    m_document->syncToAllPersistent();
    // Persist immediately so the reset survives in both file and QSettings modes;
    // for a mounted sub-config this writes through the host.
    if (!save()) {
        qWarning() << "WConfig::resetToDefaults: failed to save after reset"
                   << m_lastSaveErrors;
    }

    m_hasRestartRequiredChanges = false;
}

bool WConfig::hasRestartRequiredChanges() const {
    return m_hasRestartRequiredChanges;
}

void WConfig::setHasRestartRequiredChanges(bool value) {
    m_hasRestartRequiredChanges = value;
}

QStringList WConfig::lastSaveErrors() const { return m_lastSaveErrors; }

bool WConfig::load() {
    // Mirrors save(): a plain mounted sub-config has no backend of its own and its
    // subtree lives in the host's file, so there is nothing to read here.
    if (!m_storage) {
        if (!m_mountedIn.isNull())
            return true;
        m_lastSaveErrors.clear();
        m_lastSaveErrors << tr("No storage backend is configured");
        return false;
    }
    m_lastSaveErrors.clear();
    if (!m_storage->isReady()) {
        m_lastSaveErrors << tr("No storage backend is configured");
        return false;
    }
    if (!m_storage->load(m_document, excludedMountRoots()))
        return false;
    // A nullptr payload tells listeners the whole tree was reloaded, so an open
    // settings page rebuilds instead of refreshing a single item.
    emitConfigChanged(nullptr);
    return true;
}

bool WConfig::loadFromFile(const QString &filePath) {
    if (filePath.isEmpty())
        return false;
    m_storage.reset(new WConfigFileStorage(filePath));
    return load();
}

void WConfig::beginUpdate() {
    QWriteLocker locker(lock());
    ++m_updateDepth;
}

void WConfig::endUpdate() {
    QWriteLocker locker(lock());
    if (m_updateDepth <= 0)
        return;
    if (--m_updateDepth > 0)
        return;

    // Take the queue out first, then release the write lock before emitting: the
    // slots may re-enter the config, and a notification must not be sent while the
    // tree is still held for writing.
    const QList<WConfigDataBase *> pending = m_pendingChanged;
    m_pendingChanged.clear();
    const bool structurePending = m_structurePending;
    const StructureChange change = m_pendingStructure;
    const QString path = m_pendingStructurePath;
    m_structurePending = false;
    m_pendingStructurePath.clear();

    locker.unlock();
    for (WConfigDataBase *data : pending)
        emit configChanged(data);
    if (structurePending)
        emit structureChanged(change, path);
}

void WConfig::setDisplayFilter(const QString &viewerPath, WConfigFilterMode mode,
                               const QStringList &keys) {
    {
        QWriteLocker locker(lock());
        if (!m_document)
            return;
        WConfigViewer *viewer = viewerPath.isEmpty()
                                    ? m_document->root()
                                    : m_document->root()->findChildViewer(viewerPath);
        if (!viewer)
            return;
        viewer->setDisplayFilter(mode, keys);
    }
    // Nothing in the tree changed, but every page showing this directory has to be
    // rebuilt, so this reuses the whole-tree notification.
    emitConfigChanged(nullptr);
}

void WConfig::emitConfigChanged(WConfigDataBase *data) {
    if (m_updateDepth > 0) {
        // Deduplicate by pointer: a batch that touches the same item many times
        // notifies it once. nullptr ("whole tree reloaded") is queued too.
        if (!m_pendingChanged.contains(data))
            m_pendingChanged.append(data);
        return;
    }
    emit configChanged(data);
}

void WConfig::emitStructureChanged(StructureChange change, const QString &path) {
    if (m_updateDepth > 0) {
        // One structural notification per batch is enough to rebuild the page.
        if (!m_structurePending) {
            m_structurePending = true;
            m_pendingStructure = change;
            m_pendingStructurePath = path;
        }
        return;
    }
    emit structureChanged(change, path);
}

} // namespace we::config