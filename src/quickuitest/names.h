// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// File names of a run's pictures: NN-<scenario>-<step>.png.

#pragma once

#include <QString>

namespace QuickUiTest {

// name reduced to lowercase letters, digits and single dashes; "x" when
// nothing is left.
QString screenshotNamePart(const QString &name);

// The file name of the picture of step index of scenario:
// NN-<scenario>-<step>.png, NN at least two digits.
QString screenshotFileName(int index, const QString &scenario, const QString &step);

} // namespace QuickUiTest
