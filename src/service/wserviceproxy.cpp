/**
 * @file wserviceproxy.cpp
 * @brief Implementation of WServiceProxy.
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
#include "WECore/service/wserviceproxy.h"

#include <QFutureWatcher>
#include <QMetaObject>
#include <QTimer>

#include <exception>
#include <stdexcept>

namespace we {

/**
 * @brief Private data for WServiceProxy (d-pointer pattern).
 */
class WServiceProxyPrivate
{
public:
    WServiceProxyPrivate(WWidgetManager *bus, WServiceRegistry *registry)
        : bus(bus)
        , registry(registry)
    {
    }

    WWidgetManager *bus = nullptr;        ///< Borrowed event bus.
    WServiceRegistry *registry = nullptr; ///< Borrowed service registry.
};

namespace {

/**
 * @brief Completes one call, resolving the service lazily when needed.
 *
 * If the service is already registered the request is dispatched right away.
 * Otherwise the waiter listens for serviceRegistered and dispatches as soon as
 * the name appears; a single-shot timer bounded by the call timeout guarantees
 * the future is completed even when the service never shows up. The waiter
 * deletes itself once the future is finished.
 */
class ServiceCallWaiter : public QObject
{
public:
    ServiceCallWaiter(WWidgetManager *bus, WServiceRegistry *registry,
                      const QString &serviceName, const QVariant &data,
                      int timeoutMs)
        : m_bus(bus)
        , m_registry(registry)
        , m_serviceName(serviceName)
        , m_data(data)
        , m_timeoutMs(timeoutMs > 0 ? timeoutMs : 5000)
    {
        m_promise.start();

        if (!m_bus || !m_registry) {
            fail(QObject::tr("Service proxy has no event bus or registry"));
            return;
        }

        // Fast path: the service is known, so dispatch without waiting.
        if (m_registry->hasService(m_serviceName)) {
            dispatch();
            return;
        }

        // Slow path: wait for the service to appear, bounded by the timeout.
        m_regConn = connect(m_registry, &WServiceRegistry::serviceRegistered,
                            this, [this](const QString &name) {
                                if (name == m_serviceName)
                                    dispatch();
                            });
        // The service may have been registered between the check above and the
        // connection being made; dispatch it if so.
        if (m_registry->hasService(m_serviceName)) {
            dispatch();
            return;
        }

        m_timer = new QTimer(this);
        m_timer->setSingleShot(true);
        connect(m_timer, &QTimer::timeout, this, [this]() {
            fail(QObject::tr("Service '%1' was not registered in time")
                     .arg(m_serviceName));
        });
        m_timer->start(m_timeoutMs);
    }

    QFuture<QVariant> future() { return m_promise.future(); }

private:
    /// Resolves the topic and forwards the request to the event bus.
    void dispatch()
    {
        disconnect(m_regConn);
        if (m_timer)
            m_timer->stop();

        const QString topic = m_registry->requestTopic(m_serviceName);
        if (topic.isEmpty()) {
            fail(QObject::tr("Service '%1' could not be resolved")
                     .arg(m_serviceName));
            return;
        }

        auto *watcher = new QFutureWatcher<QVariant>(this);
        connect(watcher, &QFutureWatcher<QVariant>::finished, this,
                [this, watcher]() {
                    watcher->deleteLater();
                    try {
                        m_promise.addResult(watcher->result());
                    } catch (const std::exception &) {
                        m_promise.setException(std::current_exception());
                    }
                    m_promise.finish();
                    deleteLater();
                });
        watcher->setFuture(m_bus->request(topic, m_data, m_timeoutMs));
    }

    /// Completes the future with an error and releases the waiter.
    void fail(const QString &message)
    {
        m_promise.setException(
            std::make_exception_ptr(std::runtime_error(message.toStdString())));
        m_promise.finish();
        deleteLater();
    }

    WWidgetManager *m_bus = nullptr;
    WServiceRegistry *m_registry = nullptr;
    QString m_serviceName;
    QVariant m_data;
    int m_timeoutMs = 5000;
    QPromise<QVariant> m_promise;
    QMetaObject::Connection m_regConn;
    QTimer *m_timer = nullptr;
};

} // namespace

WServiceProxy::WServiceProxy(WWidgetManager *bus, WServiceRegistry *registry)
    : d_ptr(new WServiceProxyPrivate(bus, registry))
{
}

WServiceProxy::~WServiceProxy() = default;

bool WServiceProxy::isAvailable(const QString &serviceName) const
{
    return d_ptr->registry && d_ptr->registry->hasService(serviceName);
}

QList<ServiceInfo>
WServiceProxy::discover(const QString &ifaceId) const
{
    if (!d_ptr->registry)
        return {};
    return d_ptr->registry->discover(ifaceId);
}

QFuture<QVariant> WServiceProxy::call(const QString &serviceName,
                                      const QVariant &data, int timeoutMs)
{
    auto *waiter = new ServiceCallWaiter(d_ptr->bus, d_ptr->registry,
                                         serviceName, data, timeoutMs);
    return waiter->future();
}

} // namespace we
