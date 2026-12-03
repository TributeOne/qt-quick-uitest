// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// Which scenarios of a list run: the selection by names and the reasons a
// selected scenario is skipped.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace QuickUiTest {

// What the selection needs to know of a scenario.
struct ScenarioInfo
{
    // The scenario's name in the protocol and in the list of names.
    QString name;
    // The scenario changes what it runs against; skipped on a read-only target.
    bool mutating = false;
    // The later scenarios depend on it: when it fails the rest is skipped.
    bool required = false;
    // Runs only when the list of names has it, never in a run of all scenarios.
    bool onlyWhenNamed = false;
};

// The names in a comma list, trimmed, without the empty ones.
QStringList parseScenarioNames(const QString &list);

// The positions in scenarios of the scenarios of a run, in the order of scenarios:
// those names lists, or with no names every scenario but the onlyWhenNamed
// ones. Names no scenario has are left to unknownScenarioNames().
QList<int> selectScenarios(const QList<ScenarioInfo> &scenarios, const QStringList &names);

// The names in names that no scenario of scenarios has, in their order.
QStringList unknownScenarioNames(const QList<ScenarioInfo> &scenarios, const QStringList &names);

// What to say about unknown names: "<source> names unknown scenarios: a, b.
// Known: x, y." source is where the names came from, as the user set them.
QString unknownScenariosMessage(const QString &source, const QStringList &unknown,
                                const QList<ScenarioInfo> &scenarios);

// Why scenario does not run, as the note of its skipped record; empty when it
// runs. stoppedBy: the name of a required scenario that failed before, or
// empty. A mutating scenario is skipped where mutations are not allowed;
// target is the word of the run's target for the note.
QString skipNote(const ScenarioInfo &scenario, const QString &stoppedBy, bool mutationsAllowed,
                 const QString &target);

} // namespace QuickUiTest
