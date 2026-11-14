/**
 * @file wlocalserver.cpp
 * @brief Implementation of the local HTTP entry point.
 *
 * @author howdy213
 * @date 2026-10-31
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
#include "WECore/system/wlocalserver.h"

#include "WECore/def/wedef.h"
#include "WECore/metadata/WEvent.h"
#include "WECore/system/wurlscheme.h"
#include "WECore/widget/wwidgetmanager.h"

#include <QDebug>
#include <QHash>
#include <QHostAddress>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include <utility>

namespace we {

using namespace Consts;

/// How long a request waits for a subscriber to answer before the server replies
/// with the default acknowledgement.
constexpr int kResponseTimeoutMs = 1500;

WLocalServer::WLocalServer(WUrlScheme *urlScheme, WWidgetManager *widgetManager,
                           QObject *parent)
    : QObject(parent), m_urlScheme(urlScheme), m_widgetManager(widgetManager) {
    if (m_urlScheme)
        connect(m_urlScheme, &WUrlScheme::instanceSchemeChanged, this,
                &WLocalServer::onSchemeChanged);

    if (m_widgetManager) {
        // Plugins answer a local request by publishing this topic.
        m_widgetManager->subscribe(
            QString::fromLatin1(Topics::UrlResponse), this,
            SubscribeFunc([this](const WEvent &event) {
                const QString id =
                    event.msg.map.value(QString::fromLatin1(Data::RequestId))
                        .toString();
                auto it = m_pending.find(id);
                if (it == m_pending.end())
                    return;
                QTcpSocket *socket = it.value();
                m_pending.erase(it);
                const QString body =
                    event.msg.map.value(QString::fromLatin1(Data::Response))
                        .toString();
                writeReply(socket, 200, body);
            }));
    }

    restartFromScheme();
}

WLocalServer::~WLocalServer() { stop(); }

int WLocalServer::portFromScheme(const QString &scheme) {
    static const QRegularExpression pattern(QStringLiteral("^we-(\\d{5})$"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(scheme.trimmed());
    if (!match.hasMatch())
        return 0;
    return match.captured(1).toInt();
}

bool WLocalServer::start(int port, QString *error) {
    stop();
    if (port <= 0 || port > 65535) {
        if (error)
            *error = tr("Invalid port %1.").arg(port);
        return false;
    }
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::LocalHost, static_cast<quint16>(port))) {
        if (error)
            *error = m_server->errorString();
        delete m_server;
        m_server = nullptr;
        m_port = 0;
        return false;
    }
    connect(m_server, &QTcpServer::newConnection, this,
            &WLocalServer::onNewConnection);
    m_port = port;
    emit listening(port);
    return true;
}

void WLocalServer::stop() {
    // Pending requests must be answered before the listener goes away, otherwise
    // the clients wait until their own timeout.
    for (QTcpSocket *socket : std::as_const(m_pending))
        writeReply(socket, 503, QStringLiteral("{\"ok\":false}"));
    m_pending.clear();
    m_buffers.clear();

    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }
    m_port = 0;
}

bool WLocalServer::isListening() const { return m_server && m_server->isListening(); }

int WLocalServer::port() const { return m_port; }

void WLocalServer::restartFromScheme() {
    const int port = m_urlScheme ? portFromScheme(m_urlScheme->instanceScheme()) : 0;
    if (port == 0) {
        qWarning() << "WLocalServer: no valid URL scheme, local server not started";
        return;
    }
    QString error;
    if (!start(port, &error)) {
        qWarning() << "WLocalServer: cannot listen on 127.0.0.1:" << port << error;
        // The port is taken, so the scheme's number is unusable: switch to a
        // free one. setInstanceScheme() emits instanceSchemeChanged, which comes
        // back here and rebinds the server on the new port. The retry is deferred
        // so that a temporarily held port (a just-terminated run) gets a chance
        // to be released first.
        QTimer::singleShot(500, this, [this]() {
            if (!m_urlScheme)
                return;
            if (!m_urlScheme->ensureAvailableInstanceScheme())
                QTimer::singleShot(3000, this, &WLocalServer::restartFromScheme);
        });
    }
}

void WLocalServer::onSchemeChanged() { restartFromScheme(); }

void WLocalServer::onNewConnection() {
    if (!m_server)
        return;
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        socket->setParent(this);
        connect(socket, &QTcpSocket::readyRead, this, &WLocalServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, socket,
                &QTcpSocket::deleteLater);
        // A socket that disappears while its request is still pending must be
        // forgotten, otherwise the delayed reply writes to a dangling pointer.
        connect(socket, &QObject::destroyed, this,
                [this, socket]() { forgetSocket(socket); });
        // A client that connects but never sends is dropped by the timeout.
        QTimer::singleShot(kResponseTimeoutMs, socket, [this, socket]() {
            if (socket->bytesAvailable() == 0 &&
                socket->state() == QAbstractSocket::ConnectedState) {
                writeReply(socket, 408, QStringLiteral("{\"ok\":false}"));
            }
        });
    }
}

void WLocalServer::onReadyRead() {
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    const QByteArray chunk = socket->readAll();
    m_buffers[socket] += chunk;
    const QByteArray &data = m_buffers[socket];
    const int headerEnd = data.indexOf("\r\n\r\n");
    if (headerEnd < 0)
        return;

    const QByteArray head = data.left(headerEnd);
    m_buffers.remove(socket);

    const QList<QByteArray> lines = head.split('\n');
    if (lines.isEmpty()) {
        writeReply(socket, 400, QStringLiteral("{\"ok\":false}"));
        return;
    }
    const QByteArray requestLine = lines.first().trimmed();
    const QList<QByteArray> parts = requestLine.split(' ');
    if (parts.size() < 2) {
        writeReply(socket, 400, QStringLiteral("{\"ok\":false}"));
        return;
    }

    Request request;
    request.method = QString::fromLatin1(parts.at(0)).toUpper();
    request.target = QString::fromLatin1(parts.at(1));
    handleRequest(socket, request);
}

void WLocalServer::handleRequest(QTcpSocket *socket, const Request &request) {
    if (!m_widgetManager) {
        writeReply(socket, 503, QStringLiteral("{\"ok\":false}"));
        return;
    }

    // Absolute request targets (http://127.0.0.1:port/suite) are reduced to
    // their path and query; ordinary targets already are that.
    QUrl requested(request.target);
    QString path;
    QString query;
    if (requested.isValid() && requested.scheme().startsWith(QStringLiteral("http"))) {
        path = requested.path();
        query = requested.query();
    } else {
        const int q = request.target.indexOf(QLatin1Char('?'));
        if (q >= 0) {
            path = request.target.left(q);
            query = request.target.mid(q + 1);
        } else {
            path = request.target;
        }
    }

    // Republish as the instance's own scheme, so a subscriber treats an HTTP
    // link exactly like a custom protocol link.
    const QString scheme =
        m_urlScheme ? m_urlScheme->instanceScheme() : QString();
    QString urlText;
    if (scheme.isEmpty())
        urlText = QStringLiteral("http://127.0.0.1:%1%2").arg(m_port).arg(path);
    else
        urlText = scheme + QLatin1Char(':') + path;
    if (!query.isEmpty())
        urlText += QLatin1Char('?') + query;

    dispatchUrl(QUrl(urlText), socket);
}

void WLocalServer::dispatchUrl(const QUrl &url, QTcpSocket *socket) {
    if (!m_widgetManager) {
        writeReply(socket, 503, QStringLiteral("{\"ok\":false}"));
        return;
    }

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_pending.insert(id, socket);

    // 1) The plain URL topic: window-show listeners react without replying.
    WEvent urlEvent(QString::fromLatin1(Topics::Url));
    urlEvent.msg.map.insert(QString::fromLatin1(Data::Url), QVariant::fromValue(url));
    urlEvent.msg.map.insert(QString::fromLatin1(Data::Plugin), QString());
    m_widgetManager->publish(urlEvent);

    // 2) The request topic: subscribers reply by publishing Topics::UrlResponse
    //    with the same request id.
    WEvent requestEvent(QString::fromLatin1(Topics::UrlRequest));
    requestEvent.msg.map.insert(QString::fromLatin1(Data::Url),
                                QVariant::fromValue(url));
    requestEvent.msg.map.insert(QString::fromLatin1(Data::RequestId), id);
    requestEvent.correlationId = id;
    m_widgetManager->publish(requestEvent);

    QTimer::singleShot(kResponseTimeoutMs, this, [this, id]() {
        auto it = m_pending.find(id);
        if (it == m_pending.end())
            return;
        QTcpSocket *pending = it.value();
        m_pending.erase(it);
        writeReply(pending, 200,
                   QStringLiteral("{\"ok\":true,\"message\":\"url delivered\"}"));
    });
}

void WLocalServer::forgetSocket(QTcpSocket *socket) {
    m_buffers.remove(socket);
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (it.value() == socket)
            it = m_pending.erase(it);
        else
            ++it;
    }
}

void WLocalServer::writeReply(QTcpSocket *socket, int status, const QString &body) {
    // The client may already be gone (the socket is deleted shortly after a
    // disconnect), in which case there is nobody to write to.
    if (!socket || socket->state() == QAbstractSocket::UnconnectedState)
        return;
    const QByteArray reason =
        status == 200 ? "OK"
                      : status == 204 ? "No Content"
                                      : status == 400 ? "Bad Request"
                                                      : status == 408 ? "Request Timeout"
                                                                      : "Service Unavailable";
    const QByteArray payload = body.toUtf8();
    QByteArray response;
    response += "HTTP/1.1 " + QByteArray::number(status) + " " + reason + "\r\n";
    response += "Content-Type: application/json; charset=utf-8\r\n";
    response += "Content-Length: " + QByteArray::number(payload.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += payload;
    socket->write(response);
    socket->flush();
    socket->disconnectFromHost();
}

} // namespace we
