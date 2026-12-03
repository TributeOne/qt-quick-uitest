// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The example app as a person starts it: the window Main of the module
// Counter. The scenario program (scenarios/tst_scenarios.cpp) creates the
// same window under Qt Quick Test.

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

// The app's QML module is a static library.
Q_IMPORT_QML_PLUGIN(CounterPlugin)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Counter", "Main");
    return app.exec();
}
