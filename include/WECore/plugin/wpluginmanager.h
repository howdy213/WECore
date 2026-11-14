/**
 * @file wpluginmanager.h
 * @brief Plugin manager - loads, tracks, and communicates with plugins.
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
#ifndef PLUGINMANAGER_H
#define PLUGINMANAGER_H

#include <QObject>
#include <QUuid>
#include <QVariant>
#include <QVector>
#include <QSet>
#include <functional>

#include "WECore/def/wedef.h"
#include "WECore/plugin/wpluginmessage.h"
#include "WECore/plugin/wpluginstatemachine.h"

namespace we {

/**
 * @brief Callback that may fill in the initialisation message before
 * WPluginInterface::init() is invoked.
 * @param msg Mutable WMessage handed to init().
 */
using InitDataProc = std::function<void(WMessage &msg)>;

class WPluginManagerPrivate;

/**
 * @brief Central registry owning and routing messages between plugins.
 *
 * Assigns instance UUIDs, keeps plugin metadata persistent, drives the
 * load/init/unload lifecycle and routes messages by plugin name.
 *
 * @note Non-copyable. To store it inside a QVariant use a pointer
 *       (`Q_DECLARE_METATYPE(we::WPluginManager *)`).
 */
class WE_EXPORT WPluginManager : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY(WPluginManager)

public:
    explicit WPluginManager(QObject *parent = nullptr);

    ~WPluginManager() override;

    /**
     * @brief Registers a plugin and assigns it a unique instance UUID.
     * @return true on success; false for a null plugin.
     *
     * The display name is made unique and the metadata is persisted to the
     * plugin's configuration file.
     */
    bool addPlugin(WPlugin *plugin);

    /**
     * @brief Loads the plugin's backend (DLL or EXE).
     * @return true if the plugin was loaded, or was already loaded; false if
     *         it is null or not registered.
     */
    bool loadPlugin(WPlugin *plugin);

    /**
     * @brief Initialises a loaded plugin and registers its widget.
     * @param plugin The plugin to initialise (must be loaded and registered).
     * @param proc   Optional callback that can extend the initialisation
     *               message.
     * @return true on success.
     *
     * EXE plugins whose "Init" metadata equals "default" are deliberately
     * skipped (returns false).
     */
    bool initPlugin(WPlugin *plugin, InitDataProc proc = [](WMessage &) {});

    /**
     * @brief Unloads a plugin (the instance is kept in the registry).
     * @return true if the plugin was unloaded.
     */
    bool unloadPlugin(WPlugin *plugin);

    /**
     * @brief Unregisters a plugin after unloading it (used by hot-plug rescan).
     * @return true if the plugin was registered and is now removed.
     *
     * The WWidgetManager registration is dropped as well. The WPlugin object
     * itself is not deleted; ownership stays with its creator.
     */
    bool removePlugin(WPlugin *plugin);

    /**
     * @brief Unloads a plugin without removing it from the registry.
     * @return true if the plugin was unloaded.
     */
    bool hotUnloadPlugin(WPlugin *plugin);

    /// Unloads every plugin and drops the successfully unloaded ones.
    void unloadAllPlugins();

    /// UUID of the first plugin named @p name, or a null UUID if not found.
    QUuid getPluginByName(const QString &name) const;

    /// Plugin instance for @p id, or null if not registered.
    WPlugin *getPluginById(const QUuid &id) const;

    /// Raw pointers to all registered plugins (ownership stays with callers).
    QVector<WPlugin *> allPluginsInst() const;

    /**
     * @brief Stores a metadata value, returning the value actually kept.
     * @param id    Plugin instance UUID.
     * @param key   Metadata key.
     * @param value Requested value.
     * @return For Plugin::Name, a unique name derived from @p value; for any
     *         other key, @p value unchanged.
     */
    QVariant setPluginData(const QUuid &id, const QString &key,
                           const QVariant &value);

    /// UUIDs of all plugins whose @p key metadata equals @p value.
    QVector<QUuid> getPluginByAttr(const QString &key,
                                   const QVariant &value) const;

    /// UUIDs of all registered plugins.
    QVector<QUuid> allPluginsId() const;

    /**
     * @brief Dependency UUIDs (or legacy names) of @p plugin that are not
     *        currently registered, or whose registered plugin is disabled.
     * @return An empty list when every dependency is satisfied.
     */
    QStringList missingDependencies(WPlugin *plugin) const;

    /**
     * @brief Registered plugins ordered so that every dependency precedes the
     *        plugins that require it (Kahn topological sort).
     * @return Plugin UUIDs in load order. Cyclic nodes are appended last.
     */
    QVector<QUuid> topologicalOrder() const;

    /**
     * @brief UUIDs of registered plugins that sit on a dependency cycle.
     * @return The cyclic plugin UUIDs; empty when the graph is acyclic.
     *
     * A cyclic plugin can never be loaded in dependency order, so loadPlugin()
     * rejects it with an explicit error instead of loading an arbitrary order.
     */
    QSet<QUuid> dependencyCycles() const;

    /**
     * @brief Enables or disables a plugin, persisting the "Enabled" metadata.
     * @return true on success; false for an unregistered plugin.
     *
     * Disabling an already-loaded plugin unloads it; enabling does not load it.
     */
    bool setPluginEnabled(WPlugin *plugin, bool enabled);

    /// true when @p plugin is enabled and not temporarily disabled.
    bool isPluginEnabled(const WPlugin *plugin) const;

    /**
     * @brief Flags plugins whose previous run died while loading them.
     * @return Instance UUIDs of the plugins detected as crashed.
     *
     * Relies on the persisted "LoadGuard": a guard still set means the process
     * loading that plugin never finished. Each detection increments
     * "CrashCount", records "LastCrash" and moves the plugin to
     * PluginState::Crashed. Call once at start-up, before loading plugins.
     */
    QVector<QUuid> detectCrashes();

    /**
     * @brief Temporarily disables a plugin (persisted "TempDisabled").
     * @return true on success; false for an unregistered plugin.
     *
     * A temporarily disabled plugin is not loaded (isPluginEnabled() is false)
     * but keeps the user's "Enabled" switch, so it can be re-enabled later by
     * clearing the flag.
     */
    bool setPluginTempDisabled(WPlugin *plugin, bool disabled);

    /// Instance UUIDs of the plugins currently in the Crashed state.
    QVector<QUuid> crashedPlugins() const;

    /**
     * @brief Elects the single active main widget among enabled "MainWidget"
     *        plugins.
     * @param preferred UUID (local or fixed) to prefer when several candidates
     *                  exist. Pass a null UUID to auto-elect the sole candidate.
     * @return The elected plugin's local UUID; a null UUID when the choice is
     *         ambiguous and no valid @p preferred was given.
     *
     * Exactly one candidate (or @p preferred) has its "ActiveMainWidget"
     * metadata set to true; every other candidate is cleared.
     */
    QUuid electMainWidget(const QUuid &preferred = QUuid());

signals:
    /// Emitted whenever a plugin enters a new lifecycle state.
    void pluginStateChanged(const QUuid &id, we::PluginState state);

    /// Emitted when plugins or their enablement metadata change.
    void pluginListChanged();

    /// Emitted for every plugin detected as crashed, with its crash count.
    void pluginCrashed(const QUuid &id, int crashCount);

public slots:
    /**
     * @brief Delivers @p msg to the plugin named WMessage::dest.
     * @return true if the target plugin exists and has a valid interface.
     */
    bool sendMsg(we::WMessage &msg);

private:
    QString makeUniquePluginName(const QString &baseName,
                                 const QUuid &excludeId) const;

    /// Resolves a dependency reference (fixed UUID, instance UUID, or name).
    WPlugin *findDependency(const QString &ref) const;

    /// Shared Kahn's-algorithm core for topologicalOrder()/dependencyCycles().
    /// When @p cyclic is non-null it receives the ids that could not be ordered.
    QVector<QUuid> dependencyOrder(QSet<QUuid> *cyclic) const;

private:
    QScopedPointer<WPluginManagerPrivate> d_ptr;
    Q_DECLARE_PRIVATE(WPluginManager)
};

} // namespace we

Q_DECLARE_METATYPE(we::WPluginManager *)

#endif // PLUGINMANAGER_H