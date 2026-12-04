// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The receiver's line server: one JSON object per line in, one per line
// out, in the order the commands came. An "id" of a command comes back in
// its answer.

#pragma once

#include "controller.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTcpServer>

class QTcpSocket;

namespace QuickUiTest::Remote {

class Server : public QObject
{
public:
    explicit Server(QObject *parent = nullptr);

    // Listens on the loopback interface; port 0 lets the system pick.
    bool listen(quint16 port);
    quint16 port() const { return m_server.serverPort(); }

private:
    void accept();
    void read();
    void runNext();
    void answer(QTcpSocket *socket, const QJsonObject &answer);

    Controller m_controller;
    // The one controller; a second connection is told so and closed.
    QPointer<QTcpSocket> m_socket;
    QList<QByteArray> m_lines;
    bool m_running = false;
    // Last, so it goes first: it closes its sockets when it goes, and what
    // a closing socket still calls here reads the members above.
    QTcpServer m_server;
};

} // namespace QuickUiTest::Remote
