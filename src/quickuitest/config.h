// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reading the values of a run (environment variables, say) with their
// rules, collecting every problem instead of stopping at the first.
//
// The reader knows no name: the embedding program asks for each value by
// the name its own start script uses.

#pragma once

#include <QHash>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace QuickUiTest {

// Whether url names this machine itself: the host is localhost, an IPv4
// address in 127.0.0.0/8 or the IPv6 loopback ::1. A name that only
// contains such a host, an address of the local network and the wildcard
// 0.0.0.0 are not. What a run may change by default: a program on a
// throwaway service of its own machine.
bool isLoopbackUrl(const QUrl &url);

class ConfigReader
{
public:
    // Over values by name. A missing value and an empty one are the same;
    // every value is trimmed.
    explicit ConfigReader(const QHash<QString, QString> &values);

    // Over the process environment.
    static ConfigReader fromEnvironment();

    // The value name has when it is missing or empty, stated by the
    // embedding program before it reads. Trimmed and checked by the rules
    // below like a given value; an empty one takes the default away.
    void setDefault(const QString &name, const QString &value);

    // The value of name, trimmed; its default when it is missing or empty,
    // empty without one. No rule.
    QString text(const QString &name) const;

    // The value of name, which must not be empty; rule ends the problem
    // "<name> must <rule>".
    QString required(const QString &name, const QString &rule);

    // The value of name, which must be one of words.
    QString oneOf(const QString &name, const QStringList &words);

    // The value of name as an http or https URL with a host; example goes
    // into the problem.
    QUrl httpUrl(const QString &name, const QString &example);

    // The value of name, which must be one word: not empty, no whitespace.
    // what ends the problem "<name> must name <what>, without spaces".
    QString word(const QString &name, const QString &what);

    // The value of name, which must match pattern as a whole; rule ends
    // the problem "<name> must be <rule>".
    QString matching(const QString &name, const QRegularExpression &pattern, const QString &rule);

    // The value of name as a comma list of names (parseScenarioNames).
    QStringList names(const QString &name) const;

    // Adds a problem of the caller's own.
    void addProblem(const QString &problem);

    bool ok() const { return m_problems.isEmpty(); }
    QStringList problems() const { return m_problems; }

    // headline, then one line "- <problem>" per problem.
    QString errorText(const QString &headline) const;

private:
    QHash<QString, QString> m_values;
    QHash<QString, QString> m_defaults;
    QStringList m_problems;
};

} // namespace QuickUiTest
