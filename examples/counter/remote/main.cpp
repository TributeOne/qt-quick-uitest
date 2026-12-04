// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The example app as a test build with the receiver of a remote
// controller: the same window as the app itself (../main.cpp), and
// QuickUiTest::Remote::start(), which listens where the environment asks
// for it (QUICKUITEST_REMOTE=1). A program of its own, so that the app a
// person starts never holds the receiver.

#include "quickuitestremote/remote.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

// The app's QML module is a static library.
Q_IMPORT_QML_PLUGIN(CounterPlugin)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Counter", "Main");
    QuickUiTest::Remote::start();
    return app.exec();
}
