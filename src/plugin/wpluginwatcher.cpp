/**
 * @file wpluginwatcher.cpp
 * @brief Implementation of WPluginWatcher.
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
#include "WECore/plugin/wpluginwatcher.h"

#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wpluginconfigmanager.h"
#include "WECore/plugin/wpluginloader.h"
#include "WECore/plugin/wpluginmanager.h"

using namespace we::Consts;

namespace we {

/// Reads and parses a plugin metadata file; an empty object on failure.
static QJsonObject readJsonObject(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QJsonObject();
    const QByteArray content = file.readAll();
    file.close();
    return QJsonDocument::fromJson(content).object();
}

/// Canonical form used to compare registered plugins with on-disk files.
static QString canonicalPath(const QString &path) {
    if (path.isEmpty())
        return QString();
    return QFileInfo(path).canonicalFilePath();
}

WPluginWatcher::WPluginWatcher(WPluginManager *manager, WPluginLoader *loader,
                               QObject *parent)
    : QObject(parent),
      m_manager(manager),
      m_loader(loader),
      m_fsWatcher(new QFileSystemWatcher(this)),
      m_debounce(new QTimer(this)) {
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(m_interval);
    connect(m_debounce, &QTimer::timeout, this, [this] {
        rescan();
        refreshWatchedPaths();
    });
    connect(m_fsWatcher, &QFileSystemWatcher::directoryChanged, this,
            &WPluginWatcher::onPathChanged);
    connect(m_fsWatcher, &QFileSystemWatcher::fileChanged, this,
            &WPluginWatcher::onPathChanged);
}

WPluginWatcher::~WPluginWatcher() {
    // Owned plugins stay registered in the manager; drop only the tracking set.
    m_owned.clear();
}

bool WPluginWatcher::watch(const QString &pluginsDirectory) {
    if (!m_manager)
        return false;
    if (pluginsDirectory.isEmpty())
        return false;

    const QDir dir(pluginsDirectory);
    if (!dir.exists())
        return false;

    m_root = dir.absolutePath();
    m_rootConfig = QDir(m_root).filePath(
        QFileInfo(QString::fromLatin1(Plugins::ConfigPath)).fileName());

    refreshWatchedPaths();
    return true;
}

void WPluginWatcher::stop() {
    if (!m_fsWatcher->directories().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->directories());
    if (!m_fsWatcher->files().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->files());
    m_debounce->stop();
    m_root.clear();
    m_rootConfig.clear();
    m_owned.clear();
}

void WPluginWatcher::setDebounceInterval(int milliseconds) {
    m_interval = qMax(0, milliseconds);
    m_debounce->setInterval(m_interval);
}

QStringList WPluginWatcher::watchedDirectories() const {
    return m_fsWatcher->directories();
}

void WPluginWatcher::onPathChanged(const QString &path) {
    emit directoryChanged(path);
    // Restart the timer so a burst of notifications triggers a single rescan.
    m_debounce->start(m_interval);
}

void WPluginWatcher::refreshWatchedPaths() {
    if (m_root.isEmpty())
        return;

    // Remove stale watches first so repeated calls stay idempotent.
    if (!m_fsWatcher->directories().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->directories());
    if (!m_fsWatcher->files().isEmpty())
        m_fsWatcher->removePaths(m_fsWatcher->files());

    // Parse the plugin tree first and collect each package's storage root. A
    // package's storage root (and the temp/logs/data/config directories beneath it)
    // holds runtime data rather than plugin structure; watching them recursively
    // attaches hundreds of directory handles and triggers
    // "FindNextChangeNotification failed".
    WPluginConfigManager cfg;
    const bool cfgLoaded = cfg.loadFromFile(m_rootConfig);
    QStringList storageRoots;
    if (cfgLoaded) {
        cfg.traverse([&storageRoots](WPluginTreeNode *node) {
            if (!node->dataDir.isEmpty())
                storageRoots.append(node->dataDir);
        });
    }
    const auto isInPackageStorage = [&storageRoots](const QString &path) {
        for (const QString &root : storageRoots) {
            if (path == root || path.startsWith(root + QLatin1Char('/')))
                return true;
        }
        return false;
    };

    QStringList dirs;
    dirs.append(m_root);

    QDirIterator it(m_root, QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString dir = it.next();
        if (isInPackageStorage(dir))
            continue;
        dirs.append(dir);
    }
    m_fsWatcher->addPaths(dirs);

    // Also watch the metadata files: editing a plugin's "Enabled" flag (or any
    // other key) from elsewhere should be picked up without a directory change.
    QStringList files;
    if (!m_rootConfig.isEmpty() && QFileInfo::exists(m_rootConfig))
        files.append(m_rootConfig);

    if (cfgLoaded) {
        cfg.traverse([&files](WPluginTreeNode *node) {
            if (node->isContainer || node->absolutePath.isEmpty())
                return;
            if (QFileInfo::exists(node->absolutePath))
                files.append(node->absolutePath);
        });
    }
    m_fsWatcher->addPaths(files);
}

void WPluginWatcher::autoLoadPlugin(WPlugin *plugin) {
    if (!plugin || !m_manager)
        return;
    if (m_loader) {
        m_loader->loadAndInit(plugin->localUuid());
        return;
    }
    if (m_manager->loadPlugin(plugin))
        m_manager->initPlugin(plugin);
}

void WPluginWatcher::rescan() {
    if (m_root.isEmpty() || !m_manager)
        return;
    if (m_rescanning) {
        // A change landed while a rescan is already running; the debounce timer has
        // already fired for it, so remember it and run one more pass when the
        // current one finishes instead of silently dropping it.
        m_rescanPending = true;
        return;
    }

    m_rescanning = true;

    // 1. Snapshot every leaf entry of the on-disk configuration tree.
    QHash<QString, QJsonObject> onDisk; // canonical file path -> object
    WPluginConfigManager cfg;
    if (cfg.loadFromFile(m_rootConfig)) {
        cfg.traverse([&onDisk](WPluginTreeNode *node) {
            if (node->isContainer || node->absolutePath.isEmpty())
                return;
            const QString canonical = canonicalPath(node->absolutePath);
            if (canonical.isEmpty())
                return;
            onDisk.insert(canonical, readJsonObject(node->absolutePath));
        });
    }

    bool changed = false;

    // 2. Drop plugins whose configuration file no longer exists on disk.
    const QVector<WPlugin *> registered = m_manager->allPluginsInst();
    for (WPlugin *plugin : registered) {
        const QFileInfo info(plugin->configPath());
        // Some scan paths store a directory; those cannot be file-compared.
        if (info.isDir())
            continue;
        const QString canonical = canonicalPath(plugin->configPath());
        if (!canonical.isEmpty() && onDisk.contains(canonical))
            continue;

        if (!m_manager->removePlugin(plugin))
            continue;
        if (m_owned.remove(plugin))
            delete plugin;
        changed = true;
    }

    // 3. Register plugins that were copied in since the last scan.
    QSet<QString> registeredCfg;
    const QVector<WPlugin *> nowRegistered = m_manager->allPluginsInst();
    for (WPlugin *plugin : nowRegistered) {
        const QString canonical = canonicalPath(plugin->configPath());
        if (!canonical.isEmpty())
            registeredCfg.insert(canonical);
    }

    for (auto it = onDisk.cbegin(); it != onDisk.cend(); ++it) {
        if (registeredCfg.contains(it.key()))
            continue;
        if (it.value().isEmpty())
            continue;

        WPlugin *plugin = new WPlugin(m_manager);
        plugin->readConfig(it.key(), it.value());
        plugin->readEmbeddedMetadata();
        if (!m_manager->addPlugin(plugin)) {
            // Already registered under the same local UUID (e.g. a copied
            // config): keep the existing instance and discard the probe.
            delete plugin;
            continue;
        }
        m_owned.insert(plugin);
        changed = true;
        if (m_autoLoad && plugin->enabled())
            autoLoadPlugin(plugin);
    }

    m_rescanning = false;

    // A request arrived mid-rescan: run one more pass (deferred so callers of this
    // rescan return first).
    if (m_rescanPending) {
        m_rescanPending = false;
        QTimer::singleShot(0, this, &WPluginWatcher::rescan);
    }

    if (changed)
        emit pluginsChanged();
}

} // namespace we
