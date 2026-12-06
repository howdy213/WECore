/**
 * @file wpluginmanager.cpp
 * @brief Implementation of WPluginManager.
 *
 * Contains the private data class and all method definitions.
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

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <WECore/def/wedef.h>
#include <WECore/metadata/wmetadocument.h>
#include <WECore/utils/wpath.h>

#include <algorithm>
#include <exception>
#include <type_traits>
#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wplugininterface.h"
#include "WECore/plugin/wpluginmanager.h"
#include "WECore/we/we.h"
#include "WECore/we/webase.h"
#include "WECore/widget/wwidgetmanager.h"

using namespace we::Consts;

namespace we {

/**
 * @brief Private state of WPluginManager (d-pointer pattern).
 */
class WPluginManagerPrivate {
public:
    /// Registry: instance UUID -> plugin. The manager does not own the plugins.
    QHash<QUuid, WPlugin *> plugins;

    /// Plugins whose WPluginInterface::init() has already run since the last
    /// load. The manager is the only caller of init(), so keeping this here makes
    /// initialisation idempotent no matter how many paths reach it (the host
    /// loader, the hot watcher, a plugin initialising its siblings, ...). The
    /// entry is dropped again whenever the plugin is unloaded.
    QSet<QUuid> initialized;
};

/// Invokes @p fn and turns any C++ exception thrown by plugin code into a plain
/// failure, so that a misbehaving plugin cannot unwind through the framework
/// and terminate the whole application. @p threw (when given) distinguishes an
/// exception from a normal "returned false".
template <typename Fn>
static bool safeInvoke(Fn &&fn, bool *threw = nullptr) {
    if (threw)
        *threw = false;
    try {
        if constexpr (std::is_void_v<std::invoke_result_t<Fn>>) {
            fn();
            return true;
        } else {
            return fn();
        }
    } catch (const std::exception &) {
        if (threw)
            *threw = true;
        return false;
    } catch (...) {
        if (threw)
            *threw = true;
        return false;
    }
}

// Construction / Destruction

WPluginManager::WPluginManager(QObject *parent)
    : QObject(parent), d_ptr(new WPluginManagerPrivate) {}

// d_ptr frees the registry only; WPlugin instances are owned by the caller.
WPluginManager::~WPluginManager() = default;

// Plugin registration

namespace {

/// Identity carried by one instance folder (`<data root>/<uuid>/config.json`).
struct InstanceIdentity {
    QString uuid;          ///< plugin's fixed UUID (may be empty for orphans)
    QString configPath;    ///< descriptor path as stored (may be stale)
    QString configPathRel; ///< descriptor path relative to the exe
};

/// Normalises a path for comparison: cleaned, forward slashes and, on Windows,
/// case-folded because the file system is case-insensitive there.
QString normalizedPath(const QString &path) {
    if (path.isEmpty())
        return {};
    QString p = QDir::cleanPath(path);
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
#ifdef Q_OS_WIN
    p = p.toLower();
#endif
    return p;
}

/// Reads the identity of @p folder from its config.json. The same file holds the
/// plugin's business configuration; identity keys are read-only here.
bool readInstanceIdentity(const QFileInfo &folder, InstanceIdentity *out) {
    const QString dir = folder.absoluteFilePath();

    QFile configFile(QDir(dir).filePath(QString::fromLatin1(Package::ConfigFile)));
    if (!configFile.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    const QJsonObject cfg =
        QJsonDocument::fromJson(configFile.readAll()).object();
    configFile.close();
    if (cfg.isEmpty())
        return false;

    out->uuid = cfg.value(Plugin::Uuid).toString();
    out->configPath = cfg.value(Plugin::ConfigPath).toString();
    out->configPathRel = cfg.value(Instance::ConfigPathRel).toString();
    if (out->uuid.isEmpty() && out->configPath.isEmpty() &&
        out->configPathRel.isEmpty())
        return false;
    return true;
}

/// Returns the last @p count non-empty segments of a normalised path.
QStringList pathTail(const QString &path, int count) {
    QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    return parts.mid(qMax(0, parts.size() - count));
}

} // namespace

/// Finds the instance UUID already assigned to @p plugin by a previous run.
///
/// Instance identity is the descriptor location, never the plugin's fixed UUID
/// alone: the same plugin may have several instances on disk. Matching order:
///   1. ConfigPathRel (descriptor relative to the exe) - survives moving the tree;
///   2. ConfigPath (absolute descriptor path);
///   3. unique two-segment path suffix as a last resort.
/// The fixed UUID only filters candidate folders to those belonging to the same
/// plugin, so two instances of one plugin are never merged.
static QUuid findExistingLocalUuid(const WPlugin *plugin) {
    if (!plugin)
        return QUuid();

    const QDir dataRoot(WPath().getDataFolder());
    if (!dataRoot.exists())
        return QUuid();

    const QUuid pluginUuid = plugin->uuid();
    const QString descriptor = plugin->configPath();
    const QString exeFolder = WPath().getModuleFolder();
    const QString descriptorRel =
        descriptor.isEmpty()
            ? QString()
            : normalizedPath(QDir(exeFolder).relativeFilePath(descriptor));
    const QString descriptorAbs = normalizedPath(descriptor);

    struct Candidate {
        QUuid id;
        QString rel;
        QString path;
        QDateTime modified;
    };
    QVector<Candidate> candidates;

    const QFileInfoList folders =
        dataRoot.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo &folder : folders) {
        const QUuid id(folder.fileName());
        if (id.isNull())
            continue;

        InstanceIdentity identity;
        if (!readInstanceIdentity(folder, &identity))
            continue;

        // Folders normally belong to the same plugin only when the fixed UUID
        // matches. An exact descriptor-path match is even stronger evidence: it
        // also recovers instances whose stored UUID was corrupted by an older
        // run, so their local UUID (and the default-main choice) stays stable.
        const QString candidateRel = normalizedPath(identity.configPathRel);
        const QString candidatePath = normalizedPath(identity.configPath);
        const bool sameDescriptor =
            (!descriptorRel.isEmpty() && !candidateRel.isEmpty() &&
             candidateRel == descriptorRel) ||
            (!descriptorAbs.isEmpty() && !candidatePath.isEmpty() &&
             candidatePath == descriptorAbs);
        if (!pluginUuid.isNull() && !sameDescriptor) {
            const QUuid storedUuid(identity.uuid);
            if (storedUuid.isNull() || storedUuid != pluginUuid)
                continue;
        }

        Candidate candidate;
        candidate.id = id;
        candidate.rel = candidateRel;
        candidate.path = candidatePath;
        candidate.modified = folder.lastModified();
        candidates.append(candidate);
    }

    if (candidates.isEmpty())
        return QUuid();

    // Deterministic tie-breaker: newer folder first, then UUID for a stable order.
    const auto pick = [](QVector<Candidate> list) -> QUuid {
        std::sort(list.begin(), list.end(),
                  [](const Candidate &a, const Candidate &b) {
                      if (a.modified != b.modified)
                          return a.modified > b.modified;
                      return a.id.toString() < b.id.toString();
                  });
        return list.first().id;
    };

    if (!descriptorRel.isEmpty()) {
        QVector<Candidate> exact;
        for (const Candidate &candidate : candidates) {
            if (!candidate.rel.isEmpty() && candidate.rel == descriptorRel)
                exact.append(candidate);
        }
        if (!exact.isEmpty())
            return pick(exact);
    }

    if (!descriptorAbs.isEmpty()) {
        QVector<Candidate> exact;
        for (const Candidate &candidate : candidates) {
            if (!candidate.path.isEmpty() && candidate.path == descriptorAbs)
                exact.append(candidate);
        }
        if (!exact.isEmpty())
            return pick(exact);
    }

    // Last resort: a unique match on the last two path segments. Only applied
    // when exactly one instance matches, so ambiguity never merges instances.
    if (!descriptorAbs.isEmpty()) {
        const QStringList wanted = pathTail(descriptorAbs, 2);
        if (!wanted.isEmpty()) {
            QVector<Candidate> suffix;
            for (const Candidate &candidate : candidates) {
                if (candidate.path.isEmpty())
                    continue;
                if (pathTail(candidate.path, wanted.size()) == wanted)
                    suffix.append(candidate);
            }
            if (suffix.size() == 1)
                return suffix.first().id;
        }
    }

    return QUuid();
}

bool WPluginManager::addPlugin(WPlugin *plugin) {
    Q_D(WPluginManager);
    if (!plugin)
        return false;

    QUuid newId = plugin->localUuid();
    // No id declared by the descriptor: reuse the one persisted in the data
    // folder so a restart or rescan keeps the same instance.
    if (newId.isNull())
        newId = findExistingLocalUuid(plugin);
    if (newId.isNull())
        newId = QUuid::createUuid();

    // Already registered (for example a repeated scan): keep the first instance
    // so that a rescan cannot create duplicate registrations.
    if (d->plugins.contains(newId))
        return false;

    plugin->setMetaData(Plugin::LocalUuid, newId);

    // Store the descriptor path relative to the exe in config.json together with
    // the rest of the state, so instance discovery survives moving the install.
    const QString exeFolder = WPath().getModuleFolder();
    const QString descriptor = plugin->configPath();
    if (!descriptor.isEmpty()) {
        QString relative =
            QDir::cleanPath(QDir(exeFolder).relativeFilePath(descriptor));
        relative.replace(QLatin1Char('\\'), QLatin1Char('/'));
        plugin->setMetaData(Instance::ConfigPathRel, relative);
    }

    // Unified storage root <module folder>/data/<local uuid>/ holds only two
    // entries: config.json (configuration + identity) and data/ (its data).
    WPath().ensureDataFolder(newId);
    // Restore the state the previous run persisted in config.json.
    plugin->loadInstanceConfig();

    const QString baseName = plugin->name();
    const QString uniqueName = makeUniquePluginName(baseName, newId);
    plugin->setName(uniqueName);
    // The descriptor is never modified; persist identity and state straight into
    // the single config.json in the data folder.
    plugin->persistMetaData();

    d->plugins.insert(newId, plugin);

    // A plugin that was disabled in a previous run must not be loaded.
    if (!plugin->enabled())
        plugin->setState(PluginState::Disabled);

    emit pluginListChanged();
    return true;
}

// Loading / Unloading

bool WPluginManager::loadPlugin(WPlugin *plugin) {
    Q_D(WPluginManager);
    if (!plugin) {
        qWarning() << tr("WPluginManager::loadPlugin: Plugin is null");
        return false;
    }

    QUuid localUuid = plugin->localUuid();
    if (!d->plugins.contains(localUuid)) {
        qWarning() << tr("WPluginManager::loadPlugin: Plugin not found in "
                         "registry: %1")
                          .arg(localUuid.toString());
        return false;
    }

    if (plugin->available()) {
        qDebug() << "WPluginManager::loadPlugin: Plugin already loaded:"
                 << plugin->name();
        return true;
    }

    // A disabled plugin is never loaded; keep it parked in the Disabled state.
    if (!isPluginEnabled(plugin)) {
        plugin->setLastError(tr("The plugin is disabled"));
        if (plugin->getState() != PluginState::Disabled) {
            plugin->setState(PluginState::Disabled);
            emit pluginStateChanged(localUuid, PluginState::Disabled);
        }
        return false;
    }

    // Dependencies must be registered and enabled before the backend loads.
    const QStringList missing = missingDependencies(plugin);
    if (!missing.isEmpty()) {
        const QString msg =
            tr("Missing dependencies: %1").arg(missing.join(QStringLiteral(", ")));
        plugin->setLastError(msg);
        plugin->setState(PluginState::Error);
        emit pluginStateChanged(localUuid, PluginState::Error);
        qWarning() << "WPluginManager::loadPlugin:" << plugin->name() << msg;
        return false;
    }

    // A plugin on a dependency cycle can never be loaded in dependency order;
    // reject it explicitly instead of loading an arbitrary, unstable order.
    if (dependencyCycles().contains(localUuid)) {
        const QString msg = tr("The plugin is part of a dependency cycle");
        plugin->setLastError(msg);
        plugin->setState(PluginState::Error);
        emit pluginStateChanged(localUuid, PluginState::Error);
        qWarning() << "WPluginManager::loadPlugin:" << plugin->name() << msg;
        return false;
    }

    // Persist a load guard before touching the backend. If this process dies
    // inside load()/init(), the guard survives and the next start-up detects
    // the crash (see detectCrashes()).
    plugin->setLoadGuard(true);
    plugin->persistMetaData();

    bool threw = false;
    const bool result = safeInvoke([plugin] { return plugin->load(); }, &threw);
    if (result) {
        plugin->setLastError(QString());
    } else {
        // The process survived, so this is a normal failure, not a crash:
        // drop the guard right away (initPlugin() also clears it on success).
        plugin->setLoadGuard(false);
        plugin->persistMetaData();
        if (threw)
            plugin->setLastError(tr("The plugin crashed while loading"));
        else if (plugin->lastError().isEmpty())
            plugin->setLastError(tr("Failed to load the plugin backend"));
    }
    emit pluginStateChanged(localUuid, plugin->getState());

    return result;
}

/// Unregisters the plugin's stub widget from the widget manager, if any, and
/// releases the placeholder QObject created during initPlugin().
static void removePluginWidget(WPlugin *plugin) {
    auto *widgetMgr = WApp ? WApp->getWEClass()->widgetManager() : nullptr;
    if (!widgetMgr)
        return;
    QObject *widget = widgetMgr->getWidget(plugin->localUuid());
    if (!widget)
        return;
    widgetMgr->removeWidget(plugin->localUuid());
    widget->deleteLater();
}

bool WPluginManager::unloadPlugin(WPlugin *plugin) {
    Q_D(WPluginManager);
    if (!plugin)
        return false;

    const QUuid id = plugin->localUuid();
    if (id.isNull())
        return false;

    auto it = d->plugins.find(id);
    if (it == d->plugins.end())
        return false;

    removePluginWidget(plugin);

    if (!it.value()->unload())
        return false;

    d->initialized.remove(id);
    emit pluginStateChanged(id, it.value()->getState());
    return true;
}

bool WPluginManager::removePlugin(WPlugin *plugin) {
    Q_D(WPluginManager);
    if (!plugin)
        return false;

    const QUuid id = plugin->localUuid();
    auto it = d->plugins.find(id);
    if (it == d->plugins.end() || it.value() != plugin)
        return false;

    if (plugin->available()) {
        removePluginWidget(plugin);
        plugin->unload();
    }

    d->plugins.erase(it);
    d->initialized.remove(id);
    emit pluginStateChanged(id, plugin->getState());
    emit pluginListChanged();
    return true;
}

bool WPluginManager::hotUnloadPlugin(WPlugin *plugin) {
    Q_D(WPluginManager);
    if (!plugin)
        return false;

    const QUuid id = plugin->localUuid();
    if (id.isNull())
        return false;

    auto it = d->plugins.find(id);
    if (it == d->plugins.end())
        return false;

    removePluginWidget(plugin);

    const bool ok = it.value()->unload();
    if (ok)
        d->initialized.remove(id);
    emit pluginStateChanged(id, it.value()->getState());
    return ok;
}

// Snapshot the keys first: erasing while iterating would invalidate iterators.
void WPluginManager::unloadAllPlugins() {
    Q_D(WPluginManager);
    const QVector<QUuid> ids = d->plugins.keys().toVector();
    for (const QUuid &id : ids) {
        auto it = d->plugins.find(id);
        if (it != d->plugins.end()) {
            if (it.value()->unload()) {
                d->initialized.remove(id);
                d->plugins.erase(it);
            }
        }
    }
}

// Plugin initialisation

bool WPluginManager::initPlugin(WPlugin *plugin, InitDataProc proc) {
    Q_D(WPluginManager);
    if (!plugin)
        return false;
    if (!plugin->available())
        return false;
    if (!d->plugins.contains(plugin->localUuid()))
        return false;

    // Idempotent: a plugin is initialised at most once per load cycle. Callers
    // may reach this through different paths, and loadPlugin() reports success
    // for an already loaded plugin, so without this guard init() would run twice.
    const QUuid id = plugin->localUuid();
    if (d->initialized.contains(id))
        return true;

    // Reaching this point means the process survived load() and is about to run
    // the plugin's init(); whatever the outcome, the load guard is cleared on
    // exit because the process did not die.
    struct GuardReset {
        WPlugin *plugin;
        ~GuardReset() {
            if (plugin && plugin->loadGuard()) {
                plugin->setLoadGuard(false);
                plugin->persistMetaData();
            }
        }
    } guardReset{plugin};

    const QString type = plugin->type();

    // EXE plugins may opt out of initialisation: an empty "Init" (or the
    // legacy literal "default") skips initialisation.
    if (type == QLatin1String("exe")) {
        const QString initFlag = plugin->initArg();
        if (initFlag.isEmpty() || initFlag == QLatin1String("default"))
            return false;
    }

    auto *widgetMgr = WApp->getWEClass()->widgetManager();
    WPluginInterface *iface = plugin->inst();
    if (!iface)
        return false;

    WMessage data;
    QVariant varBase, varPlugin;
    varBase.setValue(static_cast<WEBase *>(WE::inst()));
    varPlugin.setValue(plugin);
    data.map.insert(Data::WEBase, varBase);
    data.map.insert(Data::Plugin, varPlugin);
    // Tell the plugin whether the framework elected it as THE main widget, so
    // that only one host performs the shared (e.g. plugin loading) work.
    data.map.insert(Data::IsMainWidget, plugin->isActiveMainWidget());
    data.object = new QObject(this);

    // Register the plugin widget with the global widget manager.
    widgetMgr->addWidget(plugin->localUuid(), data.object, plugin->inst());
    widgetMgr->setAttr(data.object, Widget::Name, plugin->name());
    widgetMgr->setAttr(data.object, Widget::ParentUuid, plugin->localUuid());

    proc(data);
    bool threw = false;
    const bool ok = safeInvoke([iface, &data] { return iface->init(data); }, &threw);
    if (ok) {
        plugin->setLastError(QString());
        // A successful init clears the consecutive crash counter.
        plugin->setCrashCount(0);
        plugin->persistMetaData();
        d->initialized.insert(id);
    } else if (threw) {
        plugin->setLastError(tr("The plugin crashed while initialising"));
    } else if (plugin->lastError().isEmpty()) {
        plugin->setLastError(tr("Plugin initialisation failed"));
    }
    emit pluginStateChanged(plugin->localUuid(), plugin->getState());
    return ok;
}

// Queries

QVector<QUuid> WPluginManager::getPluginByAttr(const QString &key,
                                               const QVariant &value) const {
    Q_D(const WPluginManager);
    QVector<QUuid> result;
    for (auto it = d->plugins.cbegin(); it != d->plugins.cend(); ++it) {
        if (it.value()->getMetaData(key) == value)
            result.append(it.key());
    }
    return result;
}

QUuid WPluginManager::getPluginByName(const QString &name) const {
    const QVector<QUuid> list = getPluginByAttr(Plugin::Name, name);
    return list.isEmpty() ? QUuid() : list.first();
}

WPlugin *WPluginManager::getPluginById(const QUuid &id) const {
    Q_D(const WPluginManager);
    return d->plugins.value(id, nullptr);
}

QVector<QUuid> WPluginManager::allPluginsId() const {
    Q_D(const WPluginManager);
    return d->plugins.keys().toVector();
}

QVector<WPlugin *> WPluginManager::allPluginsInst() const {
    Q_D(const WPluginManager);
    return d->plugins.values().toVector();
}

// Dependency resolution & ordering

/// Matches a dependency reference against a plugin's fixed UUID, instance UUID
/// or (legacy) display name.
WPlugin *WPluginManager::findDependency(const QString &ref) const {
    Q_D(const WPluginManager);
    if (ref.isEmpty())
        return nullptr;

    const QUuid refUuid(ref);
    for (auto it = d->plugins.cbegin(); it != d->plugins.cend(); ++it) {
        WPlugin *candidate = it.value();
        if (!refUuid.isNull() && (candidate->uuid() == refUuid ||
                                  candidate->localUuid() == refUuid))
            return candidate;
        if (candidate->name() == ref)
            return candidate;
    }
    return nullptr;
}

QStringList WPluginManager::missingDependencies(WPlugin *plugin) const {
    QStringList missing;
    if (!plugin)
        return missing;

    const QStringList deps = plugin->dependencies();
    for (const QString &dep : deps) {
        if (dep.isEmpty())
            continue;
        WPlugin *provider = findDependency(dep);
        if (!provider || provider == plugin || !isPluginEnabled(provider))
            missing.append(dep);
    }
    return missing;
}

QVector<QUuid> WPluginManager::topologicalOrder() const {
    return dependencyOrder(nullptr);
}

QSet<QUuid> WPluginManager::dependencyCycles() const {
    QSet<QUuid> cyclic;
    dependencyOrder(&cyclic);
    return cyclic;
}

QVector<QUuid> WPluginManager::dependencyOrder(QSet<QUuid> *cyclic) const {
    Q_D(const WPluginManager);

    const QVector<QUuid> ids = d->plugins.keys().toVector();
    QHash<QUuid, int> indegree;
    QHash<QUuid, QVector<QUuid>> dependents; // provider -> plugins relying on it

    for (const QUuid &id : ids)
        indegree.insert(id, 0);

    for (const QUuid &id : ids) {
        WPlugin *plugin = d->plugins.value(id);
        // Optional dependencies only influence load order when present: a missing
        // provider is skipped below, so they never block loading.
        QStringList deps = plugin->dependencies();
        deps += plugin->optionalDependencies();
        for (const QString &dep : deps) {
            WPlugin *provider = findDependency(dep);
            if (!provider || provider == plugin ||
                !indegree.contains(provider->localUuid()))
                continue;
            dependents[provider->localUuid()].append(id);
            indegree[id] += 1;
        }
    }

    QVector<QUuid> queue;
    for (const QUuid &id : ids) {
        if (indegree.value(id) == 0)
            queue.append(id);
    }

    QVector<QUuid> ordered;
    while (!queue.isEmpty()) {
        const QUuid id = queue.takeFirst();
        ordered.append(id);
        for (const QUuid &dependent : dependents.value(id)) {
            if (--indegree[dependent] == 0)
                queue.append(dependent);
        }
    }

    // Cyclic nodes cannot be ordered; append them so none is dropped.
    if (ordered.size() != ids.size()) {
        for (const QUuid &id : ids) {
            if (!ordered.contains(id)) {
                if (cyclic)
                    cyclic->insert(id);
                ordered.append(id);
            }
        }
    }
    return ordered;
}

// Enable / disable

bool WPluginManager::isPluginEnabled(const WPlugin *plugin) const {
    return plugin && plugin->enabled() && !plugin->tempDisabled();
}

// Crash recovery

/// Flags every plugin whose previous run died while loading it. The persisted
/// load guard is the marker written by loadPlugin() before it touches the
/// backend; a value surviving to the next start-up can only mean the process
/// terminated abnormally in between.
QVector<QUuid> WPluginManager::detectCrashes() {
    Q_D(WPluginManager);
    QVector<QUuid> crashed;
    const QVector<WPlugin *> plugins = d->plugins.values().toVector();
    for (WPlugin *plugin : plugins) {
        if (!plugin->loadGuard())
            continue;

        const int count = plugin->crashCount() + 1;
        plugin->setCrashCount(count);
        plugin->setLastCrash(QDateTime::currentDateTime().toString(Qt::ISODate));
        plugin->setLoadGuard(false);
        plugin->persistMetaData();

        if (plugin->getState() != PluginState::Disabled)
            plugin->setState(PluginState::Crashed);

        crashed.append(plugin->localUuid());
        emit pluginCrashed(plugin->localUuid(), count);
        emit pluginStateChanged(plugin->localUuid(), plugin->getState());
    }
    return crashed;
}

bool WPluginManager::setPluginTempDisabled(WPlugin *plugin, bool disabled) {
    Q_D(WPluginManager);
    if (!plugin || !d->plugins.contains(plugin->localUuid()))
        return false;

    plugin->setTempDisabled(disabled);
    plugin->persistMetaData();

    const QUuid id = plugin->localUuid();
    if (disabled) {
        if (plugin->available()) {
            removePluginWidget(plugin);
            plugin->unload();
        }
        d->initialized.remove(id);
        if (plugin->getState() != PluginState::Disabled)
            plugin->setState(PluginState::Disabled);
    } else {
        // Re-enabling clears the crash history so the plugin gets a fresh start.
        plugin->setCrashCount(0);
        plugin->persistMetaData();
        if (plugin->getState() == PluginState::Disabled ||
            plugin->getState() == PluginState::Crashed)
            plugin->setState(PluginState::Unloaded);
    }

    emit pluginStateChanged(id, plugin->getState());
    emit pluginListChanged();
    return true;
}

QVector<QUuid> WPluginManager::crashedPlugins() const {
    Q_D(const WPluginManager);
    QVector<QUuid> ids;
    for (auto it = d->plugins.cbegin(); it != d->plugins.cend(); ++it) {
        if (it.value()->getState() == PluginState::Crashed)
            ids.append(it.key());
    }
    return ids;
}

bool WPluginManager::setPluginEnabled(WPlugin *plugin, bool enabled) {
    Q_D(WPluginManager);
    if (!plugin || !d->plugins.contains(plugin->localUuid()))
        return false;

    if (plugin->enabled() == enabled)
        return true;

    plugin->setEnabled(enabled);
    // Persist the switch into the plugin's instance configuration
    // (data/<local uuid>/config.json); the plugins folder stays untouched.
    plugin->persistMetaData();

    const QUuid id = plugin->localUuid();
    if (!enabled) {
        if (plugin->available())
            removePluginWidget(plugin);
        if (plugin->available())
            plugin->unload();
        d->initialized.remove(id);
        plugin->setLastError(QString());
        if (plugin->getState() != PluginState::Disabled)
            plugin->setState(PluginState::Disabled);
    } else if (plugin->getState() == PluginState::Disabled) {
        plugin->setState(PluginState::Unloaded);
    }

    emit pluginStateChanged(id, plugin->getState());
    emit pluginListChanged();
    return true;
}

// Main widget election

QUuid WPluginManager::electMainWidget(const QUuid &preferred) {
    Q_D(WPluginManager);

    QVector<WPlugin *> candidates;
    for (auto it = d->plugins.cbegin(); it != d->plugins.cend(); ++it) {
        WPlugin *plugin = it.value();
        if (plugin->mainWidget() && isPluginEnabled(plugin))
            candidates.append(plugin);
    }

    // Deterministic order keeps the election stable between runs.
    std::sort(candidates.begin(), candidates.end(),
              [](WPlugin *a, WPlugin *b) {
                  return a->localUuid().toString() < b->localUuid().toString();
              });

    WPlugin *chosen = nullptr;
    if (!preferred.isNull()) {
        for (WPlugin *candidate : candidates) {
            if (candidate->localUuid() == preferred ||
                candidate->uuid() == preferred) {
                chosen = candidate;
                break;
            }
        }
    }
    // A single candidate needs no user input; several are ambiguous (the host
    // is expected to prompt and call again with a valid @p preferred).
    if (!chosen && candidates.size() == 1)
        chosen = candidates.first();

    for (WPlugin *candidate : candidates)
        candidate->setActiveMainWidget(candidate == chosen);

    emit pluginListChanged();
    return chosen ? chosen->localUuid() : QUuid();
}

// Metadata persistence

QVariant WPluginManager::setPluginData(const QUuid &id, const QString &key,
                                       const QVariant &value) {
    Q_D(WPluginManager);
    if (!d->plugins.contains(id))
        return value;

    if (key != Plugin::Name)
        return value;

    const QString uniqueName = makeUniquePluginName(value.toString(), id);
    return QVariant::fromValue(uniqueName);
}

// Message routing

bool WPluginManager::sendMsg(WMessage &msg) {
    WPlugin *plugin = getPluginById(getPluginByName(msg.dest));
    if (!plugin)
        return false;

    WPluginInterface *iface = plugin->inst();
    if (!iface)
        return false;

    bool threw = false;
    if (!safeInvoke([iface, &msg] { iface->recMsg(msg); }, &threw)) {
        if (threw) {
            // A plugin that throws while handling a message must not take the
            // host down; park it in the Error state so it can be recovered.
            const QUuid id = plugin->localUuid();
            plugin->setLastError(tr("The plugin crashed while handling a message"));
            if (plugin->getState() != PluginState::Disabled)
                plugin->setState(PluginState::Error);
            emit pluginStateChanged(id, plugin->getState());
        }
        return false;
    }
    return true;
}

QString WPluginManager::makeUniquePluginName(const QString &baseName,
                                             const QUuid &excludeId) const {
    Q_D(const WPluginManager);

    // Collect names in use, skipping the plugin that is being renamed.
    QSet<QString> used;
    for (auto it = d->plugins.cbegin(); it != d->plugins.cend(); ++it) {
        if (it.key() == excludeId)
            continue;
        const QString name = it.value()->name();
        if (!name.isEmpty())
            used.insert(name);
    }

    if (!used.contains(baseName))
        return baseName;

    // Strip any existing " (number)" suffix to recover the root name.
    static const QRegularExpression suffixRegex(
        QRegularExpression::anchoredPattern(QStringLiteral(R"((.*) \((\d+)\))")));
    QRegularExpressionMatch match = suffixRegex.match(baseName);
    QString root = match.hasMatch() ? match.captured(1) : baseName;

    // Try "root (2)", "root (3)", ... until a free name is found. Number 1 is
    // never used to keep the naming scheme uniform.
    int suffix = 2;
    QString candidate;
    do {
        candidate = QStringLiteral("%1 (%2)").arg(root).arg(suffix);
        ++suffix;
    } while (used.contains(candidate));

    return candidate;
}
} // namespace we