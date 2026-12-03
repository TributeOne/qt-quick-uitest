// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "selection.h"

namespace QuickUiTest {

QStringList parseScenarioNames(const QString &list)
{
    QStringList names;
    const QStringList parts = list.split(QLatin1Char(','));
    for (const QString &part : parts) {
        const QString name = part.trimmed();
        if (!name.isEmpty())
            names.append(name);
    }
    return names;
}

QList<int> selectScenarios(const QList<ScenarioInfo> &scenarios, const QStringList &names)
{
    QList<int> selected;
    for (int index = 0; index < scenarios.size(); ++index) {
        const ScenarioInfo &scenario = scenarios.at(index);
        if (names.isEmpty() ? !scenario.onlyWhenNamed : names.contains(scenario.name))
            selected.append(index);
    }
    return selected;
}

QStringList unknownScenarioNames(const QList<ScenarioInfo> &scenarios, const QStringList &names)
{
    QStringList unknown;
    for (const QString &name : names) {
        bool known = false;
        for (const ScenarioInfo &scenario : scenarios)
            known = known || scenario.name == name;
        if (!known)
            unknown.append(name);
    }
    return unknown;
}

QString unknownScenariosMessage(const QString &source, const QStringList &unknown,
                                const QList<ScenarioInfo> &scenarios)
{
    QStringList known;
    for (const ScenarioInfo &scenario : scenarios)
        known.append(scenario.name);
    return QStringLiteral("%1 names unknown scenarios: %2. Known: %3.")
            .arg(source, unknown.join(QStringLiteral(", ")), known.join(QStringLiteral(", ")));
}

QString skipNote(const ScenarioInfo &scenario, const QString &stoppedBy, bool mutationsAllowed,
                 const QString &target)
{
    if (!stoppedBy.isEmpty())
        return QStringLiteral("the required scenario %1 failed").arg(stoppedBy);
    if (scenario.mutating && !mutationsAllowed)
        return QStringLiteral("mutating; not on %1").arg(target);
    return QString();
}

} // namespace QuickUiTest
