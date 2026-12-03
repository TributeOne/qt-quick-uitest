// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "config.h"

#include <QProcessEnvironment>

#include "selection.h"

namespace QuickUiTest {

ConfigReader::ConfigReader(const QHash<QString, QString> &values) : m_values(values) { }

ConfigReader ConfigReader::fromEnvironment()
{
    QHash<QString, QString> values;
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QStringList keys = environment.keys();
    for (const QString &key : keys)
        values.insert(key, environment.value(key));
    return ConfigReader(values);
}

void ConfigReader::setDefault(const QString &name, const QString &value)
{
    m_defaults.insert(name, value.trimmed());
}

QString ConfigReader::text(const QString &name) const
{
    const QString value = m_values.value(name).trimmed();
    return value.isEmpty() ? m_defaults.value(name) : value;
}

QString ConfigReader::required(const QString &name, const QString &rule)
{
    const QString value = text(name);
    if (value.isEmpty())
        m_problems.append(QStringLiteral("%1 must %2.").arg(name, rule));
    return value;
}

QString ConfigReader::oneOf(const QString &name, const QStringList &words)
{
    const QString value = text(name);
    if (words.contains(value))
        return value;
    m_problems.append(QStringLiteral("%1 must be %2, not \"%3\".")
                              .arg(name, words.join(QStringLiteral(" or ")), value));
    return QString();
}

bool isLoopbackUrl(const QUrl &url)
{
    if (!url.isValid())
        return false;
    const QString host = url.host().toLower();
    if (host.isEmpty())
        return false;
    if (host == QLatin1String("localhost"))
        return true;
    // QUrl gives an IPv6 literal without its brackets, in its short form.
    if (host == QLatin1String("::1"))
        return true;
    // 127.0.0.0/8, as a literal address only: nothing is looked up.
    static const QRegularExpression loopbackV4(
            QStringLiteral("^127\\.(\\d{1,3})\\.(\\d{1,3})\\.(\\d{1,3})$"));
    const QRegularExpressionMatch match = loopbackV4.match(host);
    if (!match.hasMatch())
        return false;
    for (int part = 1; part <= 3; ++part) {
        if (match.captured(part).toInt() > 255)
            return false;
    }
    return true;
}

QUrl ConfigReader::httpUrl(const QString &name, const QString &example)
{
    const QUrl url(text(name), QUrl::StrictMode);
    const bool usable = url.isValid()
            && (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"))
            && !url.host().isEmpty();
    if (usable)
        return url;
    m_problems.append(QStringLiteral("%1 must be an http or https URL with a host, for example %2.")
                              .arg(name, example));
    return QUrl();
}

QString ConfigReader::word(const QString &name, const QString &what)
{
    static const QRegularExpression whitespace(QStringLiteral("\\s"));
    const QString value = text(name);
    if (value.isEmpty() || value.contains(whitespace)) {
        m_problems.append(QStringLiteral("%1 must name %2, without spaces.").arg(name, what));
        return QString();
    }
    return value;
}

QString ConfigReader::matching(const QString &name, const QRegularExpression &pattern,
                               const QString &rule)
{
    const QString value = text(name);
    const QRegularExpression whole(QRegularExpression::anchoredPattern(pattern.pattern()),
                                   pattern.patternOptions());
    if (!whole.match(value).hasMatch()) {
        m_problems.append(QStringLiteral("%1 must be %2.").arg(name, rule));
        return QString();
    }
    return value;
}

QStringList ConfigReader::names(const QString &name) const
{
    return parseScenarioNames(text(name));
}

void ConfigReader::addProblem(const QString &problem)
{
    m_problems.append(problem);
}

QString ConfigReader::errorText(const QString &headline) const
{
    QString text = headline;
    for (const QString &problem : m_problems)
        text += QStringLiteral("\n- ") + problem;
    return text;
}

} // namespace QuickUiTest
