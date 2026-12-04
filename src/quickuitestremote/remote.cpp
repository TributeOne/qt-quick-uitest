// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "remote.h"

#include "messagelog.h"
#include "server.h"

#include <QCoreApplication>

#include <cstdio>

namespace QuickUiTest::Remote {

bool start()
{
    if (qEnvironmentVariable("QUICKUITEST_REMOTE") != QLatin1String("1"))
        return false;
    static Server *server = nullptr;
    if (server)
        return true;
    bool isNumber = true;
    const int port = qEnvironmentVariableIsSet("QUICKUITEST_REMOTE_PORT")
            ? qEnvironmentVariableIntValue("QUICKUITEST_REMOTE_PORT", &isNumber)
            : 0;
    if (!isNumber || port < 0 || port > 65535) {
        std::fputs("QuickUiTest::Remote: QUICKUITEST_REMOTE_PORT is no port; not started\n",
                   stderr);
        return false;
    }
    keepMessages();
    auto *candidate = new Server(QCoreApplication::instance());
    if (!candidate->listen(quint16(port))) {
        std::fprintf(stderr, "QuickUiTest::Remote: cannot listen on port %d; not started\n", port);
        delete candidate;
        return false;
    }
    server = candidate;
    // A start program reads this line.
    std::fprintf(stderr, "QUICKUITEST_REMOTE_PORT=%d\n", int(server->port()));
    std::fflush(stderr);
    return true;
}

} // namespace QuickUiTest::Remote
