/**
 * @file wserviceregistry.cpp
 * @brief Implementation of WServiceRegistry.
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
#include "WECore/service/wserviceregistry.h"

#include <QMap>
#include <QMetaObject>
#include <QPointer>
#include <QReadLocker>
#include <QReadWriteLock>
#include <QWriteLocker>

namespace we {

/**
 * @brief Private data for WServiceRegistry (d-pointer pattern).
 */
class WServiceRegistryPrivate
{
public:
    /// Describes a single registered service.
    struct ServiceInfo {
        QString requestTopic;        ///< Event bus topic for invoking the service.
        QPointer<QObject> provider;  ///< Weak pointer: cleared when the provider dies.
        QString version;             ///< Optional version descriptor.
        QString ifaceId;             ///< Optional interface identifier.
        QVariantMap metadata;        ///< Optional descriptive attributes.
    };

    mutable QReadWriteLock lock;         ///< Guards @c services (many readers, few writers).
    QMap<QString, ServiceInfo> services; ///< Service name -> information.
    /// Tracks the provider-destroyed connection of each service so replacing
    /// or unregistering a service does not leave stale handlers behind.
    QMap<QString, QMetaObject::Connection> connections;
};

WServiceRegistry::WServiceRegistry(QObject *parent)
    : QObject(parent)
    , d_ptr(new WServiceRegistryPrivate)
{
}

WServiceRegistry::~WServiceRegistry() = default;

void WServiceRegistry::registerService(const QString &serviceName,
                                       const QString &requestTopic,
                                       QObject *provider,
                                       const QString &version,
                                       const QString &ifaceId,
                                       const QVariantMap &metadata)
{
    Q_D(WServiceRegistry);
    if (serviceName.isEmpty() || requestTopic.isEmpty() || !provider)
        return;

    // Replacing an existing name keeps the registry single-valued per service.
    QMetaObject::Connection staleConn;
    bool replaced = false;
    {
        QWriteLocker locker(&d->lock);
        replaced = d->services.contains(serviceName);
        if (replaced)
            staleConn = d->connections.take(serviceName);
        d->services.insert(
            serviceName,
            WServiceRegistryPrivate::ServiceInfo{requestTopic, provider, version,
                                                 ifaceId, metadata});
    }

    // Drop the previous provider's destroyed handler before installing the new
    // one, so a replaced service is never removed by its former provider.
    if (staleConn)
        QObject::disconnect(staleConn);

    // Auto-unregister so a destroyed provider never leaves a stale entry. The
    // connection is established outside the lock; the signals are emitted
    // outside it as well so slots may safely query the registry.
    // The handler is tied to the current registration only (a replaced
    // provider's connection is disconnected above), so it can safely remove by
    // name: the QPointer in the entry is already empty at this point.
    const QMetaObject::Connection conn =
        connect(provider, &QObject::destroyed, this,
                [this, serviceName]() { unregisterService(serviceName); });
    {
        QWriteLocker locker(&d->lock);
        d->connections.insert(serviceName, conn);
    }

    if (replaced)
        emit serviceUnregistered(serviceName);
    emit serviceRegistered(serviceName);
}

void WServiceRegistry::unregisterService(const QString &serviceName)
{
    Q_D(WServiceRegistry);
    QMetaObject::Connection conn;
    bool removed = false;
    {
        QWriteLocker locker(&d->lock);
        auto it = d->services.find(serviceName);
        if (it == d->services.end())
            return;
        conn = d->connections.take(serviceName);
        d->services.erase(it);
        removed = true;
    }
    if (conn)
        QObject::disconnect(conn);
    if (removed) {
        emit serviceUnregistered(serviceName);
    }
}

bool WServiceRegistry::hasService(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    return d->services.contains(serviceName);
}

QString WServiceRegistry::requestTopic(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    auto it = d->services.constFind(serviceName);
    return (it != d->services.constEnd()) ? it->requestTopic : QString();
}

QString WServiceRegistry::serviceVersion(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    auto it = d->services.constFind(serviceName);
    return (it != d->services.constEnd()) ? it->version : QString();
}

QString WServiceRegistry::serviceIfaceId(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    auto it = d->services.constFind(serviceName);
    return (it != d->services.constEnd()) ? it->ifaceId : QString();
}

QObject *WServiceRegistry::provider(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    auto it = d->services.constFind(serviceName);
    return (it != d->services.constEnd()) ? it->provider.data() : nullptr;
}

QStringList WServiceRegistry::listServices() const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    return d->services.keys();
}

ServiceInfo WServiceRegistry::serviceInfo(const QString &serviceName) const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);
    auto it = d->services.constFind(serviceName);
    if (it == d->services.constEnd())
        return {};

    ServiceInfo info;
    info.name = serviceName;
    info.requestTopic = it->requestTopic;
    info.version = it->version;
    info.ifaceId = it->ifaceId;
    info.metadata = it->metadata;
    info.provider = it->provider.data();
    return info;
}

QList<ServiceInfo> WServiceRegistry::services() const
{
    Q_D(const WServiceRegistry);
    QReadLocker locker(&d->lock);

    QList<ServiceInfo> result;
    result.reserve(d->services.size());
    for (auto it = d->services.constBegin(); it != d->services.constEnd();
         ++it) {
        ServiceInfo info;
        info.name = it.key();
        info.requestTopic = it->requestTopic;
        info.version = it->version;
        info.ifaceId = it->ifaceId;
        info.metadata = it->metadata;
        info.provider = it->provider.data();
        result.append(info);
    }
    return result;
}

QList<ServiceInfo> WServiceRegistry::discover(const QString &ifaceId) const
{
    QList<ServiceInfo> result;
    for (const ServiceInfo &info : services()) {
        if (ifaceId.isEmpty() || info.ifaceId == ifaceId)
            result.append(info);
    }
    return result;
}

} // namespace we