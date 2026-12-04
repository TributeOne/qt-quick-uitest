// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The warnings an app logs while a controller drives it: QML's own (a
// binding that reads null, a missing type) and everything else that goes
// through qWarning() and qCritical().

#pragma once

#include <QJsonArray>

namespace QuickUiTest::Remote {

// Keeps every warning and critical message from now on, the latest 500,
// and passes each on to the handler that was installed before. Calling it
// again changes nothing.
void keepMessages();

// The messages kept since the last call, oldest first: objects with type
// ("warning" or "critical"), message and, where known, category, file and
// line.
QJsonArray takeMessages();

} // namespace QuickUiTest::Remote
