// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The runner's tests: Qt Quick Test runs every tst_*.qml in tests/qml
// (QUICK_TEST_SOURCE_DIR) against the module QuickUiTest.

#include <QtQml/QQmlExtensionPlugin>
#include <QtQuickTest>

// The module is a static library.
Q_IMPORT_QML_PLUGIN(QuickUiTestPlugin)

QUICK_TEST_MAIN(tst_scenariorunner)
