// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// Small files in a run folder through which a scenario asks the person or the
// start script for something and reads the answer: it writes
// <what>.request and waits for the answer file (a word, a code).
//
// A name is a plain file name: an empty one, one with a path separator and
// one with a leading dot are refused, so a scenario reaches nothing outside its
// run folder and no hidden file in it.
//
// And where a run's folders lie when nobody names them (runPlacesUnder).

#pragma once

#include <QString>

namespace QuickUiTest {

// How many bytes of an answer file are read: an answer is a word or a
// code, never more.
inline constexpr int runFileReadLimit = 4096;

// The path of the file name in the run folder directory; empty for a
// refused name or an empty directory.
QString runFilePath(const QString &directory, const QString &name);

// The trimmed text of the file, at most runFileReadLimit bytes of it;
// empty when it is missing, cannot be read or name is refused.
QString readRunFile(const QString &directory, const QString &name);

// Writes text as the file, replacing it. False when that failed (the
// folder is created by nobody here) or name is refused.
bool writeRunFile(const QString &directory, const QString &name, const QString &text);

// Removes the file. True when it is gone afterwards; false for a refused
// name.
bool removeRunFile(const QString &directory, const QString &name);

// The places of a run that is told none, as on a phone, where the start
// script cannot name a path inside the app's container.
struct RunPlaces
{
    // The test profile's data directory.
    QString profileDir;
    // The run folder.
    QString runDir;
};

// The places under dataDir, the data directory of the app under test:
// <dataDir>/test-profile and <dataDir>/integration-runs/<runId>, as clean
// paths. Both empty for an empty dataDir; the run folder empty for a run id
// that is no plain file name (the rule of runFilePath).
RunPlaces runPlacesUnder(const QString &dataDir, const QString &runId);

// The digits of an answer that is a code of count digits, with every
// whitespace character dropped ("123 456", "123456" and a line break);
// empty unless exactly count ASCII digits remain.
QString digitsOfAnswer(const QString &text, int count);

} // namespace QuickUiTest
