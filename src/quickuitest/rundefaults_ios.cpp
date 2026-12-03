// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The defaults of a run on an iPhone; rundefaults.cpp has the desktop's.

#include "rundefaults.h"

#include <QByteArray>
#include <QtEnvironmentVariables>

namespace QuickUiTest {

void applyRunDefaults()
{
    if (qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP"))
        qputenv("QSG_RENDER_LOOP", QByteArrayLiteral("basic"));
}

} // namespace QuickUiTest
