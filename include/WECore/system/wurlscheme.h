/**
 * @file wurlscheme.h
 * @brief Custom URL protocols: the application's own "we-<digits>://" scheme and
 * schemes registered by plugins.
 *
 * A process started by the system to open such a URL receives it as its first
 * argument, which the single instance guard then forwards to the running
 * instance; inside the process the scheme dispatcher is what turns the URL back
 * into a signal. Both halves are set up here, so a plugin only has to name its
 * scheme.
 *
 * The application's own scheme is a five digit number, so a second WECore based
 * application cannot be reached through it, and two installations on the same
 * machine stay apart. It is created on first run and kept in the shared
 * configuration, where a settings dialog can change it.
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
#ifndef WURLSCHEME_H
#define WURLSCHEME_H

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

#include "WECore/def/wedef.h"

class QUrl;

namespace we {

namespace config {
class WConfig;
}

/**
 * @brief Registers and dispatches the custom URL protocols of the application.
 *
 * Owned by the application; the URL of an incoming link is delivered through
 * urlReceived(), with @c pluginId empty when the application's own scheme was
 * used. Needs a running QCoreApplication.
 */
class WE_EXPORT WUrlScheme : public QObject {
    Q_OBJECT

public:
    explicit WUrlScheme(QObject *parent = nullptr);
    ~WUrlScheme() override;

    /**
     * @brief Reads the scheme from the shared configuration and installs it.
     *
     * A configuration without a scheme gets one generated and stored, so the
     * value survives a restart. Returns false when the configuration document is
     * unavailable, which means nothing can be persisted.
     */
    bool initialize();
    /// Uninstalls every dispatcher installed by initialize().
    void uninstall();

    /// The application's own scheme, e.g. "we-12345"; empty before initialize().
    QString instanceScheme() const { return instanceScheme_; }
    /**
     * @brief A second, human readable scheme of this instance, e.g. "custom".
     *
     * Empty when disabled. It is registered next to the numeric scheme, so both
     * "we-12345://..." and "custom://..." reach the same instance.
     */
    QString customScheme() const { return customScheme_; }
    /**
     * @brief Sets or clears (empty @p scheme) the human readable scheme.
     *
     * The name must be a valid URL scheme and must not collide with the numeric
     * instance scheme, a plugin scheme, or a protocol registered by another
     * program; otherwise @p error explains the conflict.
     */
    bool setCustomScheme(const QString &scheme, QString *error = nullptr);
    /// Whether @p scheme can be used as the custom scheme right now.
    bool isSchemeAvailable(const QString &scheme,
                           QString *error = nullptr) const;
    /**
     * @brief Selects and stores the application's own scheme.
     *
     * The whole string is expected to be "we-" followed by five digits, which is
     * what keeps instances apart; anything else is rejected with @p error set.
     * The previous scheme is unregistered from the system, and the new one is
     * registered and installed immediately.
     */
    bool setInstanceScheme(const QString &scheme, QString *error = nullptr);
    /**
     * @brief Keeps the current scheme or switches to a free one.
     *
     * The five digit number of the scheme doubles as the port of the local HTTP
     * entry point, so it has to be bindable. When the current port is free the
     * stored scheme is kept (links stay valid); otherwise a new free number is
     * selected, persisted and registered. Returns false when no scheme could be
     * made available.
     */
    bool ensureAvailableInstanceScheme();

    /// Registers @p scheme for @p pluginId and remembers it across restarts.
    bool registerPluginScheme(const QString &scheme, const QString &pluginId,
                              QString *error = nullptr);
    /// Forget @p scheme and unregister it from the system.
    bool unregisterPluginScheme(const QString &scheme);
    /// Every scheme a plugin registered, mapped to its plugin id.
    QMap<QString, QString> pluginSchemes() const { return pluginSchemes_; }
    /// Plugin that registered @p scheme, or an empty string.
    QString pluginForScheme(const QString &scheme) const;

    /// Generates "we-" plus a five digit number in [10000, 65535].
    static QString generateInstanceScheme();
    /// Whether @p scheme matches the "we-<five digits>" shape used here.
    static bool isValidInstanceScheme(const QString &scheme);
    /// Whether @p port is free; the numeric instance scheme doubles as HTTP port.
    static bool isPortAvailable(int port);
    /// Whether @p scheme follows the generic URL scheme syntax (RFC 3986).
    static bool isValidSchemeName(const QString &scheme);

    /**
     * @brief Resolves the instance scheme stored in @p config, in the exact
     *        shape "we-<digits>" that the running instance listens under.
     *
     * Shared by WUrlScheme itself and by callers such as the single instance
     * guard that need the same key without having a WUrlScheme object yet. A
     * bare number stored for the custom-typed entry is prefixed back; a missing
     * or unparsable value yields an empty string.
     */
    static QString instanceSchemeFromConfig(we::config::WConfig *config);

    /// Registers @p scheme with the operating system, pointing at this program.
    static bool registerWithSystem(const QString &scheme,
                                   QString *error = nullptr);
    /// Removes @p scheme from the operating system.
    static bool unregisterFromSystem(const QString &scheme);
    /// Whether @p scheme is currently registered with the operating system.
    static bool isRegisteredWithSystem(const QString &scheme);
    /// Command line the system runs for @p scheme; the URL arrives as %1.
    static QString registrationCommand();

signals:
    /// The application's own scheme was (re)resolved or changed, e.g. after it
    /// was edited in the settings. Listeners such as the local HTTP server use
    /// it to rebind to the new port.
    void instanceSchemeChanged(const QString &scheme);

    /**
     * @brief A link arrived.
     * @param url The complete URL.
     * @param scheme Its scheme, so a listener can filter.
     * @param pluginId Plugin the scheme belongs to; empty for the own scheme.
     */
    void urlReceived(const QUrl &url, const QString &scheme,
                     const QString &pluginId);

private slots:
    /// Receiver installed with QDesktopServices for links opened in this process.
    void onDesktopUrl(const QUrl &url);

private:
    /// Installs or refreshes the QDesktopServices handlers of every known scheme.
    bool applyHandlers();
    /// Reads the scheme and the plugin schemes out of the shared configuration.
    void readFromConfig();
    /// Writes the scheme and the plugin schemes back to the shared configuration.
    bool persistConfig();

    QString instanceScheme_;
    QString customScheme_;
    QMap<QString, QString> pluginSchemes_;
    /// Schemes the QDesktopServices handler is currently installed for.
    QStringList installedSchemes_;
};

} // namespace we

#endif // WURLSCHEME_H