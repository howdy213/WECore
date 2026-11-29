/**
 * @file wpluginrecovery.cpp
 * @brief Implementation of WPluginRecovery.
 *
 * @author howdy213
 * @date 2026-10-11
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
#include "WECore/plugin/wpluginrecovery.h"

#include <QDateTime>
#include <QTimer>

#include <utility>

#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wpluginloader.h"
#include "WECore/plugin/wpluginmanager.h"

namespace we {

WPluginRecovery::WPluginRecovery(WPluginManager *manager, WPluginLoader *loader,
                                 QObject *parent)
    : QObject(parent), m_manager(manager), m_loader(loader) {
    if (m_manager) {
        connect(m_manager, &WPluginManager::pluginStateChanged, this,
                &WPluginRecovery::onPluginStateChanged);
    }
}

WPluginRecovery::~WPluginRecovery() = default;

QVector<QUuid> WPluginRecovery::detectStartupCrashes() {
    if (!m_manager)
        return {};

    const QVector<QUuid> crashed = m_manager->detectCrashes();
    for (const QUuid &id : crashed) {
        WPlugin *plugin = m_manager->getPluginById(id);
        if (!plugin)
            continue;
        const int count = plugin->crashCount();
        emit crashDetected(id, count);
        // From the second consecutive crash on, ask the host whether the
        // plugin should be parked so it cannot crash the next run as well.
        // A plugin blocked by unsatisfied dependencies never loaded its
        // backend, so it must not surface the crash/disable prompt.
        if (count >= kDisableThreshold && !isDependencyBlocked(plugin)) {
            bool disable = false;
            if (m_confirm)
                disable = m_confirm(plugin->name(), count);
            if (disable)
                m_manager->setPluginTempDisabled(plugin, true);
        }
    }
    return crashed;
}

void WPluginRecovery::setMaxRetries(int retries) {
    m_maxRetries = qMax(0, retries);
}

void WPluginRecovery::setRetryDelay(int milliseconds) {
    m_retryDelay = qMax(0, milliseconds);
}

void WPluginRecovery::setAutoRetryEnabled(bool enabled) {
    m_autoRetry = enabled;
}

void WPluginRecovery::setConfirmDisableHandler(ConfirmDisableHandler handler) {
    m_confirm = std::move(handler);
}

int WPluginRecovery::retryAttempts(const QUuid &id) const {
    return m_attempts.value(id, 0);
}

/// Records one crash on @p plugin and persists it, so the count survives even
/// if this process dies again right away.
void WPluginRecovery::recordCrash(WPlugin *plugin) {
    if (!plugin)
        return;
    plugin->setCrashCount(plugin->crashCount() + 1);
    plugin->setLastCrash(QDateTime::currentDateTime().toString(Qt::ISODate));
    plugin->setLoadGuard(false);
    plugin->persistMetaData();
}

bool WPluginRecovery::isDependencyBlocked(WPlugin *plugin) const {
    if (!m_manager || !plugin)
        return false;
    if (!m_manager->missingDependencies(plugin).isEmpty())
        return true;
    return m_manager->dependencyCycles().contains(plugin->localUuid());
}

void WPluginRecovery::onPluginStateChanged(const QUuid &id, PluginState state) {
    if (!m_manager)
        return;

    // A plugin that finishes loading gets a fresh retry budget.
    if (state == PluginState::Loaded) {
        m_attempts.remove(id);
        return;
    }
    if (state == PluginState::Error) {
        // Missing dependencies / dependency cycles leave the plugin in Error
        // without ever loading its backend. Retrying would only fail again and
        // eventually raise a misleading crash/disable prompt, so let it wait.
        if (WPlugin *plugin = m_manager->getPluginById(id);
            plugin && isDependencyBlocked(plugin))
            return;
        scheduleRetry(id);
    }
}

void WPluginRecovery::scheduleRetry(const QUuid &id) {
    if (!m_autoRetry || !m_manager)
        return;
    if (m_pending.contains(id))
        return;

    WPlugin *plugin = m_manager->getPluginById(id);
    if (!plugin || !m_manager->isPluginEnabled(plugin))
        return;
    // Never retry (or eventually count as a crash) a plugin that is merely
    // waiting for its dependencies.
    if (isDependencyBlocked(plugin))
        return;

    const int attempt = m_attempts.value(id, 0);
    if (attempt >= m_maxRetries) {
        // The retry budget is exhausted: the plugin stays crashed.
        recordCrash(plugin);
        const int count = plugin->crashCount();
        if (plugin->getState() != PluginState::Disabled)
            plugin->setState(PluginState::Crashed);
        emit recoveryFailed(id, count);
        emit crashDetected(id, count);
        if (count >= kDisableThreshold && m_confirm &&
            m_confirm(plugin->name(), count))
            m_manager->setPluginTempDisabled(plugin, true);
        return;
    }

    m_pending.insert(id);
    m_attempts.insert(id, attempt + 1);
    const int delay = m_retryDelay * (1 << attempt);
    QTimer::singleShot(delay, this, [this, id] {
        m_pending.remove(id);
        if (retryPlugin(id))
            emit pluginRecovered(id);
    });
}

bool WPluginRecovery::retryPlugin(const QUuid &id) {
    if (!m_manager)
        return false;

    WPlugin *plugin = m_manager->getPluginById(id);
    if (!plugin || !m_manager->isPluginEnabled(plugin))
        return false;

    // Drop a half-initialised backend before reloading it.
    if (plugin->available())
        m_manager->unloadPlugin(plugin);

    const bool ok = m_loader ? m_loader->loadAndInit(id)
                             : (m_manager->loadPlugin(plugin) &&
                                m_manager->initPlugin(plugin));
    if (ok)
        m_attempts.remove(id);
    return ok;
}

bool WPluginRecovery::temporarilyDisable(const QUuid &id) {
    if (!m_manager)
        return false;
    WPlugin *plugin = m_manager->getPluginById(id);
    if (!plugin)
        return false;
    m_attempts.remove(id);
    m_pending.remove(id);
    return m_manager->setPluginTempDisabled(plugin, true);
}

bool WPluginRecovery::clearCrash(const QUuid &id) {
    if (!m_manager)
        return false;
    WPlugin *plugin = m_manager->getPluginById(id);
    if (!plugin)
        return false;
    m_attempts.remove(id);
    m_pending.remove(id);
    return m_manager->setPluginTempDisabled(plugin, false);
}

} // namespace we
