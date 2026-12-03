// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The defaults of a run on a desktop; rundefaults_ios.cpp has the iPhone's.

#include "rundefaults.h"

#include <QByteArray>
#include <QtEnvironmentVariables>

namespace QuickUiTest {

void applyRunDefaults()
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
}

} // namespace QuickUiTest
