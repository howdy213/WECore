/**
 * @file wpluginwatcher.h
 * @brief Watches the plugin directory and hot-plugs changes at runtime.
 *
 * @author howdy213
 * @date 2026-10-10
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
#ifndef WPLUGINWATCHER_H
#define WPLUGINWATCHER_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include "WECore/def/wedef.h"

class QFileSystemWatcher;
class QTimer;

namespace we {

class WPlugin;
class WPluginLoader;
class WPluginManager;

/**
 * @brief Turns the plugin directory into a live, hot-pluggable location.
 *
 * Watches the directory that holds the plugin configuration tree (and the
 * metadata files inside it) and, after a short debounce, reconciles the
 * WPluginManager registry with what is actually on disk:
 *
 *  - a plugin whose configuration file disappeared is unloaded and removed;
 *  - a newly copied plugin directory is registered, and (when autoLoad() is
 *    on) loaded and initialised through the shared WPluginLoader pipeline.
 *
 * The watcher never touches plugin files itself: the user (or an installer)
 * copies or deletes directories, and the watcher reacts.
 */
class WE_EXPORT WPluginWatcher : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY(WPluginWatcher)

public:
    /**
     * @param manager Owning plugin manager (must outlive the watcher).
     * @param loader  Optional shared load pipeline, used to auto-load newly
     *                detected plugins with the same init context as the host.
     * @param parent  Optional QObject parent.
     */
    explicit WPluginWatcher(WPluginManager *manager,
                            WPluginLoader *loader = nullptr,
                            QObject *parent = nullptr);

    ~WPluginWatcher() override;

    /**
     * @brief Starts watching @p pluginsDirectory.
     * @param pluginsDirectory Directory that contains the plugin configuration
     *        tree (its root file, e.g. "plugins.json", is discovered inside it).
     * @return false when the directory does not exist or no manager is set.
     */
    bool watch(const QString &pluginsDirectory);

    /// Stops watching and clears the current root.
    void stop();

    /// Whether the watcher currently owns a valid root directory.
    bool isWatching() const { return !m_root.isEmpty(); }

    /// Debounce interval in milliseconds (default 500).
    void setDebounceInterval(int milliseconds);

    /// Current debounce interval in milliseconds.
    int debounceInterval() const { return m_interval; }

    /// Whether newly detected plugins are loaded and initialised automatically.
    void setAutoLoad(bool enabled) { m_autoLoad = enabled; }

    /// Whether newly detected plugins are loaded and initialised automatically.
    bool autoLoad() const { return m_autoLoad; }

    /// Directories currently watched by the underlying file system watcher.
    QStringList watchedDirectories() const;

public slots:
    /**
     * @brief Reconciles the manager registry with the plugin directory.
     *
     * Registers plugins copied in and removes plugins whose configuration
     * file no longer exists. Emits pluginsChanged() when anything changed.
     */
    void rescan();

signals:
    /// Emitted after a rescan that added or removed at least one plugin.
    void pluginsChanged();

    /// Emitted for every raw file system notification, before the debounce.
    void directoryChanged(const QString &path);

private slots:
    void onPathChanged(const QString &path);

private:
    /// Rebuilds the set of watched directories and metadata files.
    void refreshWatchedPaths();

    /// Loads and initialises @p plugin through the best available pipeline.
    void autoLoadPlugin(WPlugin *plugin);

    WPluginManager *m_manager = nullptr;
    WPluginLoader *m_loader = nullptr;
    QFileSystemWatcher *m_fsWatcher = nullptr;
    QTimer *m_debounce = nullptr;
    QString m_root;
    QString m_rootConfig;
    int m_interval = 500;
    bool m_autoLoad = true;
    bool m_rescanning = false;
    /// Set when a rescan is requested while one is already running; a follow-up
    /// pass is scheduled once the current one finishes so the change is not lost.
    bool m_rescanPending = false;
    QSet<WPlugin *> m_owned; ///< Plugins this watcher instantiated.
};

} // namespace we

#endif // WPLUGINWATCHER_H
