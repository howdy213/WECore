/**
 * @file wurlscheme.cpp
 * @brief Implementation of the custom URL protocol registry.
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
#include "WECore/system/wurlscheme.h"

#include "WECore/def/wedef.h"
#include "WECore/config/WConfig.h"
#include "WECore/config/WCoreSettings.h"
#include "WECore/utils/wpath.h"
#include "WECore/we/we.h"
#include "WECore/we/webase.h"
#include "WECore/we/weclass.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QHostAddress>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QTcpServer>
#include <QUrl>
#include <QVariantMap>

#include <utility>

namespace we {

using namespace Consts;

namespace {

/// Lowest number handed out for the application's own scheme.
constexpr int kSchemeNumberMin = 10000;
/// Highest number handed out; the five digit shape is what keeps instances apart.
constexpr int kSchemeNumberMax = 65535;
/// Registry path holding the protocol handlers of the current user.
constexpr auto kRegistryClasses =
    "HKEY_CURRENT_USER\\Software\\Classes";

/// Shared configuration, or nullptr before the framework is up.
we::config::WConfig *configDocument() {
    if (!WE::inst() || !WE::inst()->getWEClass())
        return nullptr;
    return WE::inst()->getWEClass()->configManager();
}

/// Restores the "we-12345" shape from the stored configuration value.
/// The scheme may be declared as a custom configuration type whose UI value is
/// only the number, so a bare number must get the prefix back; anything else is
/// passed through unchanged.
QString normalizedScheme(const QVariant &value) {
    QString text = value.toString().trimmed();
    if (text.isEmpty())
        return text;
    if (!text.startsWith(QStringLiteral("we-"), Qt::CaseInsensitive) &&
        text.at(0).isDigit())
        text.prepend(QStringLiteral("we-"));
    return text;
}

/// Port encoded in a "we-<five digits>" scheme, or 0 when the shape is wrong.
int portOfScheme(const QString &scheme) {
    static const QRegularExpression pattern(QStringLiteral("^we-(\\d{5})$"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(scheme.trimmed());
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

/// Registry command registered for @p scheme, or an empty string.
/// QSettings maps both "." and "Default" onto the default value of the key, so
/// the literal name an older build may have written is read as a fallback.
QString registrationFor(const QString &scheme) {
#ifdef Q_OS_WIN
    QSettings settings(QString::fromLatin1(kRegistryClasses),
                       QSettings::NativeFormat);
    const QString command =
        settings.value(scheme + QStringLiteral("/shell/open/command/."))
            .toString();
    if (!command.isEmpty())
        return command;
    return settings
        .value(scheme + QStringLiteral("/shell/open/command/Default"))
        .toString();
#else
    Q_UNUSED(scheme);
    return QString();
#endif
}

} // namespace

bool WUrlScheme::isPortAvailable(int port) {
    if (port < kSchemeNumberMin || port > kSchemeNumberMax)
        return false;
    // The scheme number doubles as the local HTTP port, so a number whose port is
    // already taken would leave the instance unreachable through both entry
    // points. The probe binds and releases the port immediately, which does not
    // disturb the listener that is started right afterwards.
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, static_cast<quint16>(port)))
        return false;
    probe.close();
    return true;
}

bool WUrlScheme::isValidSchemeName(const QString &scheme) {
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*$"));
    return pattern.match(scheme.trimmed()).hasMatch();
}

WUrlScheme::WUrlScheme(QObject *parent) : QObject(parent) {}

WUrlScheme::~WUrlScheme() { uninstall(); }

QString WUrlScheme::generateInstanceScheme() {
    // Prefer a random number, but only hand out one whose port is free so the
    // local server can actually bind it.
    for (int attempt = 0; attempt < 256; ++attempt) {
        const int number = QRandomGenerator::global()->bounded(
            kSchemeNumberMin, kSchemeNumberMax + 1);
        if (isPortAvailable(number))
            return QStringLiteral("we-") + QString::number(number);
    }
    // A machine that is unusually busy still gets a scheme: scan the range once
    // instead of giving up on the first collision.
    for (int number = kSchemeNumberMin; number <= kSchemeNumberMax; ++number) {
        if (isPortAvailable(number))
            return QStringLiteral("we-") + QString::number(number);
    }
    return QStringLiteral("we-") +
           QString::number(kSchemeNumberMin);
}

bool WUrlScheme::isValidInstanceScheme(const QString &scheme) {
    static const QRegularExpression pattern(QStringLiteral("^we-(\\d{5})$"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(scheme);
    if (!match.hasMatch())
        return false;
    const int number = match.captured(1).toInt();
    return number >= kSchemeNumberMin && number <= kSchemeNumberMax;
}

QString WUrlScheme::instanceSchemeFromConfig(we::config::WConfig *config) {
    if (!config)
        return QString();
    // Base settings live in Config::Basic; the plain keys are read as a fallback
    // so configurations written before the move keep working. Both WUrlScheme
    // itself and the single instance guard go through here, so the name the
    // running instance listens under and the name a second launch forwards to
    // can never drift apart again.
    const QString schemeKey = we::config::WCoreSettings::path(Config::UrlScheme);
    const QString storedKey =
        config->contains(schemeKey) ? schemeKey
                                    : QString::fromLatin1(Config::UrlScheme);
    return normalizedScheme(config->value(storedKey));
}

QString WUrlScheme::registrationCommand() {
    const QString exe =
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    // %1 is filled in by the system when a link is opened; it is written as a
    // literal because QString::arg() would try to substitute it.
    return QStringLiteral("\"") + exe + QStringLiteral("\" \"%1\"");
}

bool WUrlScheme::registerWithSystem(const QString &scheme, QString *error) {
#ifdef Q_OS_WIN
    if (scheme.isEmpty()) {
        if (error)
            *error = tr("No scheme was given.");
        return false;
    }
    QSettings settings(QString::fromLatin1(kRegistryClasses),
                       QSettings::NativeFormat);
    // "." addresses the default value of the key, which is the one Windows reads
    // for a protocol handler.
    settings.setValue(scheme + QStringLiteral("/."),
                      tr("URL:WE Protocol"));
    // An empty "URL Protocol" value is what tells Windows this is a protocol
    // handler rather than a file type.
    settings.setValue(scheme + QStringLiteral("/URL Protocol"), QString());
    settings.setValue(scheme + QStringLiteral("/shell/open/command/."),
                      registrationCommand());
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (error)
            *error = tr("Cannot write the protocol registration for \"%1\".")
                         .arg(scheme);
        return false;
    }
    return true;
#else
    Q_UNUSED(scheme);
    if (error)
        *error = tr("Registering a URL scheme is only implemented on Windows.");
    return false;
#endif
}

bool WUrlScheme::unregisterFromSystem(const QString &scheme) {
#ifdef Q_OS_WIN
    if (scheme.isEmpty())
        return false;
    QSettings settings(QString::fromLatin1(kRegistryClasses),
                       QSettings::NativeFormat);
    settings.remove(scheme);
    settings.sync();
    return settings.status() == QSettings::NoError;
#else
    Q_UNUSED(scheme);
    return false;
#endif
}

bool WUrlScheme::isRegisteredWithSystem(const QString &scheme) {
#ifdef Q_OS_WIN
    if (scheme.isEmpty())
        return false;
    QSettings settings(QString::fromLatin1(kRegistryClasses),
                       QSettings::NativeFormat);
    return settings.contains(scheme +
                             QStringLiteral("/shell/open/command/.")) ||
           settings.contains(scheme +
                             QStringLiteral("/shell/open/command/Default"));
#else
    Q_UNUSED(scheme);
    return false;
#endif
}

void WUrlScheme::readFromConfig() {
    instanceScheme_.clear();
    customScheme_.clear();
    pluginSchemes_.clear();
    we::config::WConfig *config = configDocument();
    if (!config)
        return;
    // Parse through the shared helper so the value seen here is byte for byte
    // the one claimSingleInstance() forwards to.
    instanceScheme_ = WUrlScheme::instanceSchemeFromConfig(config);
    const QString aliasKey =
        we::config::WCoreSettings::path(Config::CustomUrlScheme);
    const QString storedAlias =
        config->contains(aliasKey) ? aliasKey
                                   : QString::fromLatin1(Config::CustomUrlScheme);
    customScheme_ = config->value(storedAlias).toString().trimmed().toLower();
    // PluginSchemes is a directory whose items are scheme → plugin id; valueMap()
    // unfolds it into the same flat map that used to live in the document.
    const QVariantMap stored =
        config->valueMap(QString::fromLatin1(Config::PluginSchemes));
    for (auto it = stored.cbegin(); it != stored.cend(); ++it)
        pluginSchemes_.insert(it.key(), it.value().toString());
}

bool WUrlScheme::persistConfig() {
    we::config::WConfig *config = configDocument();
    if (!config)
        return false;
    config->setValue(we::config::WCoreSettings::path(Config::UrlScheme),
                     instanceScheme_);
    config->setValue(we::config::WCoreSettings::path(Config::CustomUrlScheme),
                     customScheme_);
    // A scheme directory entry is created or removed on the fly to mirror the
    // in-memory registry, so it stays a plain map with no schema of its own.
    const QString prefix = QString::fromLatin1(Config::PluginSchemes) + "/";
    const QVariantMap existing =
        config->valueMap(QString::fromLatin1(Config::PluginSchemes));
    for (auto it = existing.cbegin(); it != existing.cend(); ++it) {
        if (!pluginSchemes_.contains(it.key()))
            config->remove(prefix + it.key());
    }
    for (auto it = pluginSchemes_.cbegin(); it != pluginSchemes_.cend(); ++it)
        config->setValue(prefix + it.key(), it.value());
    return config->save();
}

bool WUrlScheme::initialize() {
    if (!configDocument()) {
        qWarning() << "WUrlScheme::initialize: the shared configuration is not "
                      "available, nothing can be stored";
        return false;
    }
    readFromConfig();
    if (!isValidInstanceScheme(instanceScheme_)) {
        // First run, or a value somebody edited by hand: pick a free number and
        // keep it, so links stay valid across restarts. Port availability is not
        // re-checked here: the single instance guard must decide first whether
        // this process is the one that owns the instance, otherwise a second
        // launch would rewrite the shared scheme of the running instance.
        instanceScheme_ = generateInstanceScheme();
        persistConfig();
    }
    // A custom scheme that collided with a new instance number or a plugin
    // scheme cannot be relied on any more; drop it instead of hijacking a name.
    if (!customScheme_.isEmpty() &&
        (customScheme_.startsWith(QStringLiteral("we-")) ||
         customScheme_ == instanceScheme_.toLower() ||
         pluginSchemes_.contains(customScheme_) ||
         !isValidSchemeName(customScheme_))) {
        customScheme_.clear();
        persistConfig();
    }
    // Refreshed on every start: the command points at this executable, which may
    // have been moved since the registration was written.
    registerWithSystem(instanceScheme_);
    if (!customScheme_.isEmpty())
        registerWithSystem(customScheme_);
    emit instanceSchemeChanged(instanceScheme_);
    return applyHandlers();
}

void WUrlScheme::uninstall() {
    for (const QString &scheme : std::as_const(installedSchemes_))
        QDesktopServices::unsetUrlHandler(scheme);
    installedSchemes_.clear();
}

bool WUrlScheme::setInstanceScheme(const QString &scheme, QString *error) {
    if (!isValidInstanceScheme(scheme)) {
        if (error)
            *error = tr("\"%1\" is not a valid scheme; expected \"we-\" followed "
                        "by five digits.")
                         .arg(scheme);
        return false;
    }
    if (!customScheme_.isEmpty() &&
        scheme.compare(customScheme_, Qt::CaseInsensitive) == 0) {
        if (error)
            *error = tr("\"%1\" is already used as the custom scheme.")
                         .arg(customScheme_);
        return false;
    }
    const int port = portOfScheme(scheme);
    // Selecting the scheme that is already active is a no-op: the local server
    // may be bound to that port, which would make the availability probe fail.
    if (scheme.compare(instanceScheme_, Qt::CaseInsensitive) == 0)
        return true;
    if (!isPortAvailable(port)) {
        // The number doubles as the local HTTP port, so an occupied port would
        // leave the instance unreachable through both entry points.
        if (error)
            *error = tr("Port %1 (from \"%2\") is already in use.")
                         .arg(port)
                         .arg(scheme);
        return false;
    }
    if (!instanceScheme_.isEmpty()) {
        // The old scheme is dropped completely, so a stale link cannot reach a
        // handler that no longer exists.
        QDesktopServices::unsetUrlHandler(instanceScheme_);
        installedSchemes_.removeAll(instanceScheme_);
        unregisterFromSystem(instanceScheme_);
    }
    instanceScheme_ = scheme.toLower();
    persistConfig();
    registerWithSystem(instanceScheme_);
    emit instanceSchemeChanged(instanceScheme_);
    return applyHandlers();
}

bool WUrlScheme::isSchemeAvailable(const QString &scheme,
                                   QString *error) const {
    const QString key = scheme.trimmed().toLower();
    if (key.isEmpty()) {
        if (error)
            *error = tr("The scheme cannot be empty.");
        return false;
    }
    if (!isValidSchemeName(key)) {
        if (error)
            *error = tr("\"%1\" is not a valid scheme: use letters, digits, '+', "
                        "'-' or '.', starting with a letter.")
                         .arg(scheme);
        return false;
    }
    if (key.startsWith(QStringLiteral("we-"))) {
        if (error)
            *error = tr("Schemes starting with \"we-\" are reserved for the "
                        "numeric instance scheme.");
        return false;
    }
    if (key == instanceScheme_.toLower()) {
        if (error)
            *error = tr("\"%1\" is already used by this instance.").arg(scheme);
        return false;
    }
    if (pluginSchemes_.contains(key)) {
        if (error)
            *error = tr("\"%1\" is already registered by a plugin.").arg(scheme);
        return false;
    }
    if (key != customScheme_.toLower() && isRegisteredWithSystem(key)) {
        // Our own registration is fine (the executable may have been moved);
        // a command pointing at another program means the name is taken.
        const QString command = registrationFor(key);
        if (command.compare(registrationCommand(), Qt::CaseInsensitive) != 0) {
            if (error)
                *error = tr("\"%1\" is already registered by another program.")
                             .arg(scheme);
            return false;
        }
    }
    return true;
}

bool WUrlScheme::setCustomScheme(const QString &scheme, QString *error) {
    const QString key = scheme.trimmed().toLower();
    if (key == customScheme_.toLower())
        return true;

    if (key.isEmpty()) {
        if (!customScheme_.isEmpty()) {
            QDesktopServices::unsetUrlHandler(customScheme_);
            installedSchemes_.removeAll(customScheme_);
            unregisterFromSystem(customScheme_);
            customScheme_.clear();
            persistConfig();
            applyHandlers();
        }
        return true;
    }

    if (!isSchemeAvailable(key, error))
        return false;

    if (!customScheme_.isEmpty()) {
        QDesktopServices::unsetUrlHandler(customScheme_);
        installedSchemes_.removeAll(customScheme_);
        unregisterFromSystem(customScheme_);
    }
    customScheme_ = key;
    persistConfig();
    registerWithSystem(customScheme_);
    return applyHandlers();
}

bool WUrlScheme::ensureAvailableInstanceScheme() {
    // Keep the stored value when its port is still bindable: links written for
    // it stay valid across restarts.
    if (isValidInstanceScheme(instanceScheme_) &&
        isPortAvailable(portOfScheme(instanceScheme_)))
        return true;

    // The port was taken by another program (or by a stale process): move to a
    // free number and register it, so both the protocol and the local HTTP entry
    // point become reachable again.
    for (int attempt = 0; attempt < 8; ++attempt) {
        const QString candidate = generateInstanceScheme();
        if (candidate.isEmpty() || !isValidInstanceScheme(candidate))
            continue;
        QString error;
        if (setInstanceScheme(candidate, &error))
            return true;
        qWarning() << "WUrlScheme: cannot switch to" << candidate << error;
    }
    return false;
}

bool WUrlScheme::registerPluginScheme(const QString &scheme,
                                      const QString &pluginId,
                                      QString *error) {
    const QString key = scheme.toLower();
    if (scheme.isEmpty() || pluginId.isEmpty()) {
        if (error)
            *error = tr("A scheme and the plugin it belongs to are both "
                        "required.");
        return false;
    }
    if (key == instanceScheme_.toLower()) {
        if (error)
            *error = tr("\"%1\" is reserved for the application itself.")
                         .arg(scheme);
        return false;
    }
    if (!customScheme_.isEmpty() && key == customScheme_.toLower()) {
        if (error)
            *error = tr("\"%1\" is reserved for the custom instance scheme.")
                         .arg(scheme);
        return false;
    }
    if (!isValidSchemeName(key)) {
        if (error)
            *error = tr("\"%1\" is not a valid scheme name.").arg(scheme);
        return false;
    }
    pluginSchemes_.insert(key, pluginId);
    registerWithSystem(key);
    persistConfig();
    return applyHandlers();
}

bool WUrlScheme::unregisterPluginScheme(const QString &scheme) {
    const QString key = scheme.toLower();
    if (pluginSchemes_.remove(key) == 0)
        return false;
    unregisterFromSystem(key);
    persistConfig();
    applyHandlers();
    return true;
}

QString WUrlScheme::pluginForScheme(const QString &scheme) const {
    return pluginSchemes_.value(scheme.toLower());
}

bool WUrlScheme::applyHandlers() {
    uninstall();
    QStringList schemes;
    if (!instanceScheme_.isEmpty())
        schemes << instanceScheme_;
    if (!customScheme_.isEmpty())
        schemes << customScheme_;
    for (auto it = pluginSchemes_.cbegin(); it != pluginSchemes_.cend(); ++it) {
        if (it.key().isEmpty())
            continue;
        bool known = false;
        for (const QString &existing : std::as_const(schemes)) {
            if (existing.compare(it.key(), Qt::CaseInsensitive) == 0) {
                known = true;
                break;
            }
        }
        if (!known)
            schemes << it.key();
    }
    for (const QString &scheme : std::as_const(schemes)) {
        QDesktopServices::setUrlHandler(scheme, this, "onDesktopUrl");
        installedSchemes_ << scheme;
    }
    return !schemes.isEmpty();
}

void WUrlScheme::onDesktopUrl(const QUrl &url) {
    const QString scheme = url.scheme();
    emit urlReceived(url, scheme, pluginForScheme(scheme));
}

} // namespace we