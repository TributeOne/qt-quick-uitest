// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "server.h"

#include <QJsonDocument>
#include <QTcpSocket>

namespace QuickUiTest::Remote {

namespace {

// A command is a short line; this bounds what a stray sender can fill.
constexpr qint64 longestLine = 1024 * 1024;

QJsonObject refusal(const QString &type, const QString &message)
{
    return { { QStringLiteral("ok"), false },
             { QStringLiteral("error"),
               QJsonObject{ { QStringLiteral("type"), type },
                            { QStringLiteral("message"), message } } } };
}

} // namespace

Server::Server(QObject *parent) : QObject(parent), m_controller(this), m_server(this)
{
    connect(&m_server, &QTcpServer::newConnection, this, &Server::accept);
}

bool Server::listen(quint16 port)
{
    return m_server.listen(QHostAddress::LocalHost, port);
}

void Server::accept()
{
    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        if (m_socket) {
            answer(socket,
                   refusal(QStringLiteral("Busy"),
                           QStringLiteral("Another controller is connected.")));
            socket->disconnectFromHost();
            continue;
        }
        m_socket = socket;
        // At once, not when the socket is deleted: the next controller may
        // already be at the door.
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] {
            if (m_socket == socket)
                m_socket = nullptr;
        });
        // What a controller that left had still asked for is dropped.
        m_lines.clear();
        connect(socket, &QTcpSocket::readyRead, this, &Server::read);
    }
}

void Server::read()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || socket != m_socket)
        return;
    while (socket->canReadLine())
        m_lines.append(socket->readLine().trimmed());
    if (socket->bytesAvailable() > longestLine) {
        socket->abort();
        return;
    }
    runNext();
}

void Server::runNext()
{
    // One command at a time: a tap runs the event loop, and the next line
    // may arrive inside it.
    if (m_running)
        return;
    while (!m_lines.isEmpty()) {
        const QByteArray line = m_lines.takeFirst();
        if (line.isEmpty())
            continue;
        QTcpSocket *socket = m_socket;
        if (!socket)
            return;
        QJsonParseError error;
        const QJsonDocument document = QJsonDocument::fromJson(line, &error);
        if (!document.isObject()) {
            answer(socket,
                   refusal(QStringLiteral("BadRequest"),
                           QStringLiteral("A command is one JSON object per line.")));
            continue;
        }
        const QJsonObject request = document.object();
        const QJsonValue id = request.value(QStringLiteral("id"));
        m_running = true;
        const QPointer<QTcpSocket> asker = socket;
        m_controller.run(request, [this, asker, id](const QJsonObject &result) {
            QJsonObject withId = result;
            if (!id.isUndefined())
                withId.insert(QStringLiteral("id"), id);
            if (asker)
                answer(asker, withId);
            m_running = false;
            // Not from inside the command that just answered.
            QMetaObject::invokeMethod(this, [this] { runNext(); }, Qt::QueuedConnection);
        });
        return;
    }
}

void Server::answer(QTcpSocket *socket, const QJsonObject &answer)
{
    socket->write(QJsonDocument(answer).toJson(QJsonDocument::Compact) + '\n');
    socket->flush();
}

} // namespace QuickUiTest::Remote
