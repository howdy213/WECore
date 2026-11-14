/**
 * @file winstanceguard.cpp
 * @brief Implementation of the single instance guard.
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
#include "WECore/system/winstanceguard.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDebug>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>

namespace we {

namespace {

/// Upper bound for one forwarded message; a longer one is treated as garbage.
constexpr quint32 kMaxMessageSize = 64 * 1024;

} // namespace

WInstanceGuard::WInstanceGuard(QObject *parent) : QObject(parent) {}

WInstanceGuard::~WInstanceGuard() { close(); }

QString WInstanceGuard::serverName(const QString &key) {
    // Local socket names are file names on Unix; keep the platform independent
    // by prefixing a namespace of our own.
    return key.isEmpty() ? QString() : QStringLiteral("wecore-") + key;
}

QString WInstanceGuard::defaultKey() {
    const QString base =
        QFileInfo(QCoreApplication::applicationFilePath()).completeBaseName();
    return base.isEmpty() ? QStringLiteral("wecore") : base;
}

bool WInstanceGuard::instanceIsRunning(const QString &key, int timeoutMs) {
    if (key.isEmpty())
        return false;
    // Probing with a real connection is more reliable than asking the server
    // side: a process that died without cleaning up answers nothing.
    QLocalSocket probe;
    probe.connectToServer(serverName(key));
    if (!probe.waitForConnected(timeoutMs))
        return false;
    probe.disconnectFromServer();
    return true;
}

bool WInstanceGuard::listen(const QString &key) {
    close();
    if (key.isEmpty())
        return false;

    // A live server answers a connection, so probe first and only take the name
    // over when nothing does. Windows creates named pipes with
    // PIPE_UNLIMITED_INSTANCES, so a second QLocalServer::listen() on a name that
    // is already served still succeeds; testing it that way would miss the
    // running instance entirely.
    if (instanceIsRunning(key, 300))
        return false;

    key_ = key;
    server_ = new QLocalServer(this);
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    if (!server_->listen(serverName(key_))) {
        // Nothing answered, so the name was left behind by a process that died
        // without cleaning up; clear it and retry once.
        QLocalServer::removeServer(serverName(key_));
        if (!server_->listen(serverName(key_))) {
            qWarning() << "WInstanceGuard: cannot listen on"
                       << serverName(key_) << server_->errorString();
            return false;
        }
    }
    connect(server_, &QLocalServer::newConnection, this,
            &WInstanceGuard::onNewConnection);
    return true;
}

void WInstanceGuard::close() {
    for (QLocalSocket *socket : buffers_.keys()) {
        if (socket)
            socket->deleteLater();
    }
    buffers_.clear();
    if (server_) {
        server_->close();
        QLocalServer::removeServer(serverName(key_));
        server_->deleteLater();
        server_ = nullptr;
    }
    key_.clear();
}

bool WInstanceGuard::isListening() const {
    return server_ && server_->isListening();
}

bool WInstanceGuard::sendArguments(const QString &key,
                                   const QStringList &arguments,
                                   int timeoutMs) {
    if (key.isEmpty())
        return false;

    QByteArray block;
    QDataStream out(&block, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_0);
    out << quint32(0) << arguments;
    out.device()->seek(0);
    out << quint32(block.size() - sizeof(quint32));

    QLocalSocket socket;
    socket.connectToServer(serverName(key));
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write(block);
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(500);
    return true;
}

void WInstanceGuard::onNewConnection() {
    if (!server_)
        return;
    while (QLocalSocket *socket = server_->nextPendingConnection()) {
        buffers_.insert(socket, QByteArray());
        connect(socket, &QLocalSocket::readyRead, this,
                &WInstanceGuard::onReadyRead);
        connect(socket, &QLocalSocket::disconnected, this,
                &WInstanceGuard::onSocketDisconnected);
        emit clientConnected();
    }
}

void WInstanceGuard::onReadyRead() {
    auto *socket = qobject_cast<QLocalSocket *>(sender());
    if (!socket)
        return;
    auto it = buffers_.find(socket);
    if (it == buffers_.end())
        return;
    it.value().append(socket->readAll());

    forever {
        if (it.value().size() < int(sizeof(quint32)))
            return;
        QDataStream in(it.value());
        in.setVersion(QDataStream::Qt_6_0);
        quint32 size = 0;
        in >> size;
        if (size == 0 || size > kMaxMessageSize) {
            // Not something this protocol wrote; drop what came in and wait for a
            // well formed message rather than guessing.
            it.value().clear();
            return;
        }
        if (it.value().size() < int(sizeof(quint32)) + int(size))
            return;
        const QByteArray payload = it.value().mid(sizeof(quint32), int(size));
        it.value().remove(0, int(sizeof(quint32)) + int(size));

        QDataStream payloadStream(payload);
        payloadStream.setVersion(QDataStream::Qt_6_0);
        QStringList arguments;
        payloadStream >> arguments;
        if (payloadStream.status() == QDataStream::Ok)
            emit argumentsReceived(arguments);
    }
}

void WInstanceGuard::onSocketDisconnected() {
    auto *socket = qobject_cast<QLocalSocket *>(sender());
    if (!socket)
        return;
    buffers_.remove(socket);
    socket->deleteLater();
}

} // namespace we
