/**
 * @file winstanceguard.h
 * @brief Keeps a single instance of the application alive and forwards to it.
 *
 * The framework already refuses to start twice, but refusing is not enough: a
 * second launch usually carries something to deliver, because the user dropped a
 * file on the executable or the system started it to open a "we-xxxx://" URL. So
 * instead of failing silently the second process hands its arguments to the
 * running one through a local socket and exits.
 *
 * The name the instance listens under is the caller's choice; the framework uses
 * the application's URL scheme for it, so two different applications built on
 * WECore can never reach each other.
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
#ifndef WINSTANCEGUARD_H
#define WINSTANCEGUARD_H

#include <QByteArray>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>

#include "WECore/def/wedef.h"

class QLocalServer;
class QLocalSocket;

namespace we {

/**
 * @brief Single instance lock with argument forwarding.
 *
 * Needs a running QCoreApplication: both QLocalServer and QLocalSocket rely on
 * the event dispatcher, so listen()/sendArguments() only work once the
 * application object exists.
 */
class WE_EXPORT WInstanceGuard : public QObject {
    Q_OBJECT

public:
    explicit WInstanceGuard(QObject *parent = nullptr);
    ~WInstanceGuard() override;

    /**
     * @brief Claims @p key for this process.
     *
     * A name another live instance still answers on is not stolen: the call then
     * returns @c false and the caller is expected to sendArguments() and exit. A
     * name whose owner died without cleaning up is taken over.
     */
    bool listen(const QString &key);
    /// Releases the name; a later listen() can claim it again.
    void close();
    bool isListening() const;
    /// Name this guard listens under; empty before a successful listen().
    QString serverKey() const { return key_; }

    /// Local socket name used for @p key.
    static QString serverName(const QString &key);
    /// Key derived from the executable name, used when no scheme is available.
    static QString defaultKey();
    /// Whether a live instance answers on @p key within @p timeoutMs.
    static bool instanceIsRunning(const QString &key, int timeoutMs = 300);
    /**
     * @brief Delivers @p arguments to the instance listening on @p key.
     * @return true when the message was written; false when no instance answered.
     */
    static bool sendArguments(const QString &key, const QStringList &arguments,
                              int timeoutMs = 3000);

signals:
    /// Arguments forwarded by another process.
    void argumentsReceived(const QStringList &arguments);
    /// Another process announced itself (raised by "we-xxxx://" links etc.).
    void clientConnected();

private slots:
    void onNewConnection();
    void onReadyRead();
    void onSocketDisconnected();

private:
    QLocalServer *server_ = nullptr;
    QString key_;
    /// Bytes received per connection, so a message split over packets still parses.
    QMap<QLocalSocket *, QByteArray> buffers_;
};

} // namespace we

#endif // WINSTANCEGUARD_H
