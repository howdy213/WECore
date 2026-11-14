/**
 * @file wlocalserver.h
 * @brief Local HTTP entry point for URL driven actions.
 *
 * The server listens on 127.0.0.1 with the port taken from the instance URL
 * scheme ("we-<digits>" -> <digits>), so links, shortcuts and other programs
 * can reach the running instance both through the custom protocol and through
 * a plain HTTP request. A request is published on the event bus (the URL in
 * Data::Url, the id in Data::RequestId). Any subscriber may publish a
 * Topics::UrlResponse event carrying the same id and the reply in
 * Data::Response; the first reply is written back to the HTTP client.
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
#ifndef WLOCALSERVER_H
#define WLOCALSERVER_H

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

#include "WECore/def/wedef.h"

class QTcpServer;
class QTcpSocket;
class QUrl;

namespace we {

class WUrlScheme;
class WWidgetManager;

/**
 * @brief Listens on 127.0.0.1:<scheme digits> and turns requests into URL events.
 *
 * Owned by the application. The listener follows the URL scheme: it starts on
 * the port of the current scheme and restarts whenever the scheme changes.
 */
class WE_EXPORT WLocalServer : public QObject
{
    Q_OBJECT

public:
    WLocalServer(WUrlScheme *urlScheme, WWidgetManager *widgetManager,
                 QObject *parent = nullptr);
    ~WLocalServer() override;

    /// Binds 127.0.0.1:<digits>; @p error receives the reason on failure.
    bool start(int port, QString *error = nullptr);
    void stop();

    bool isListening() const;
    /// Bound port, or 0 when the server is not listening.
    int port() const;

    /// Extracts the port from "we-<digits>"; returns 0 when the shape is wrong.
    static int portFromScheme(const QString &scheme);

signals:
    /// Emitted after the listener successfully (re)binds.
    void listening(int port);

private slots:
    void onNewConnection();
    void onReadyRead();
    /// Rebinds after the instance URL scheme changed (e.g. edited in settings).
    void onSchemeChanged();

private:
    /// Result of parsing one HTTP request line and payload.
    struct Request {
        QString method;
        QString target;
        QString body;
    };

    void restartFromScheme();
    void handleRequest(QTcpSocket *socket, const Request &request);
    void writeReply(QTcpSocket *socket, int status, const QString &body);
    /// Removes all bookkeeping for a connection that went away.
    void forgetSocket(QTcpSocket *socket);
    /// Publishes the URL event and waits for a Topics::UrlResponse reply.
    void dispatchUrl(const QUrl &url, QTcpSocket *socket);

    WUrlScheme *m_urlScheme = nullptr;
    WWidgetManager *m_widgetManager = nullptr;
    QTcpServer *m_server = nullptr;
    int m_port = 0;
    /// Partially received HTTP headers, per connection.
    QHash<QTcpSocket *, QByteArray> m_buffers;
    /// Request id → connection waiting for a subscriber reply.
    QHash<QString, QTcpSocket *> m_pending;
};

} // namespace we

#endif // WLOCALSERVER_H
