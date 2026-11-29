/**
 * @file wpluginrecovery.h
 * @brief Supervises plugin stability: detects crashes across runs and retries
 * failed plugins automatically.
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
#ifndef WPLUGINRECOVERY_H
#define WPLUGINRECOVERY_H

#include <QHash>
#include <QObject>
#include <QSet>
#include <QUuid>
#include <functional>

#include "WECore/def/wedef.h"
#include "WECore/plugin/wpluginstatemachine.h"

namespace we {

class WPlugin;
class WPluginLoader;
class WPluginManager;

/**
 * @brief Makes plugin failures recoverable instead of fatal.
 *
 * Two complementary safeguards, both generic (no knowledge of any concrete
 * plugin):
 *
 *  - **Cross-run crash detection**: the load pipeline writes a persisted
 *    "LoadGuard" before touching a backend. A guard still set at the next
 *    start-up proves the previous process died while loading that plugin, so
 *    detectStartupCrashes() flags it, counts the crash and moves it to
 *    PluginState::Crashed. Starting from the second consecutive crash the
 *    host is asked (through setConfirmDisableHandler) whether to disable the
 *    plugin temporarily.
 *  - **Runtime automatic retry**: a plugin that fails to load or initialise
 *    enters PluginState::Error; the recovery object reloads it through the
 *    shared loader with an exponential back-off, up to maxRetries(). When the
 *    attempts are exhausted the plugin is marked Crashed.
 *
 * The object does not own plugins; it only orchestrates their recovery.
 */
class WE_EXPORT WPluginRecovery : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY(WPluginRecovery)

public:
    /**
     * @brief Callback asked before a repeatedly-crashing plugin is disabled.
     * @param pluginName Display name of the crashing plugin.
     * @param crashCount Consecutive crashes detected so far.
     * @return true to disable the plugin temporarily.
     */
    using ConfirmDisableHandler =
        std::function<bool(const QString &pluginName, int crashCount)>;

    /**
     * @param manager Owning plugin manager (must outlive this object).
     * @param loader  Shared load pipeline used for retries; when null the
     *                manager's own loadPlugin()/initPlugin() are used.
     * @param parent  Optional QObject parent.
     */
    explicit WPluginRecovery(WPluginManager *manager,
                             WPluginLoader *loader = nullptr,
                             QObject *parent = nullptr);

    ~WPluginRecovery() override;

    /// Consecutive crashes after which the host is asked to disable a plugin.
    static constexpr int kDisableThreshold = 2;

    /**
     * @brief Flags plugins whose previous run died while loading them.
     *
     * Delegates the bookkeeping to WPluginManager::detectCrashes() and, for
     * plugins that reached the disable threshold, asks the confirm handler
     * whether to disable them temporarily. Call once at start-up, before the
     * plugins are loaded.
     * @return Instance UUIDs of the detected plugins.
     */
    QVector<QUuid> detectStartupCrashes();

    /// Maximum number of automatic retries (default 3; 0 disables retrying).
    void setMaxRetries(int retries);
    int maxRetries() const { return m_maxRetries; }

    /// Base delay in milliseconds of the exponential back-off (default 1000).
    void setRetryDelay(int milliseconds);
    int retryDelay() const { return m_retryDelay; }

    /// Whether failed plugins are retried automatically (default true).
    void setAutoRetryEnabled(bool enabled);
    bool autoRetryEnabled() const { return m_autoRetry; }

    /// Handler asked before a repeatedly-crashing plugin is disabled.
    void setConfirmDisableHandler(ConfirmDisableHandler handler);

    /// Temporarily disables a plugin (persisted) and stops retrying it.
    bool temporarilyDisable(const QUuid &id);

    /// Re-enables a plugin disabled after crashes and clears its crash history.
    bool clearCrash(const QUuid &id);

    /// Consecutive automatic retries already performed for @p id.
    int retryAttempts(const QUuid &id) const;

public slots:
    /// Retries a failed plugin immediately, bypassing the back-off timer.
    bool retryPlugin(const QUuid &id);

signals:
    /// Emitted for every crash detected at start-up or after failed retries.
    void crashDetected(const QUuid &id, int crashCount);

    /// Emitted after a crashed/failed plugin was successfully recovered.
    void pluginRecovered(const QUuid &id);

    /// Emitted when a plugin stays crashed after all automatic retries.
    void recoveryFailed(const QUuid &id, int crashCount);

private slots:
    void onPluginStateChanged(const QUuid &id, we::PluginState state);

private:
    /// Schedules the next retry while attempts remain, else marks the plugin
    /// as crashed and asks whether to disable it.
    void scheduleRetry(const QUuid &id);

    /// Records a crash on @p plugin and updates its metadata.
    void recordCrash(WPlugin *plugin);

    /// True when @p plugin is held back because required dependencies are
    /// missing/disabled or because it sits on a dependency cycle.
    ///
    /// Such a failure is a configuration problem, not a crash: the backend was
    /// never touched, so it is neither retried nor counted toward the
    /// crash/disable prompt.
    bool isDependencyBlocked(WPlugin *plugin) const;

    WPluginManager *m_manager = nullptr;
    WPluginLoader *m_loader = nullptr;
    QHash<QUuid, int> m_attempts; ///< Consecutive retries per plugin.
    QSet<QUuid> m_pending;        ///< Plugins with a retry timer in flight.
    int m_maxRetries = 3;
    int m_retryDelay = 1000;
    bool m_autoRetry = true;
    ConfirmDisableHandler m_confirm;
};

} // namespace we

#endif // WPLUGINRECOVERY_H
