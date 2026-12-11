// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// What a remote controller can ask of the app, one command at a time. A
// command is a JSON object with "cmd" and its arguments; the answer is an
// object with "ok": true and the command's values, or with "ok": false and
// "error": {"type", "message"}.
//
//   hello       the protocol's version, the app, the platform, the window
//   tree        the items the window shows
//   tap, click  a finger or the mouse on an item
//   drag        a finger that goes down on an item, moves and lifts
//   get         a property of an item or of the window
//   wait        until an item shows, exists, is gone or has a value
//   scroll      an item into view, or a scrolling area by an amount
//   screenshot  the window as a PNG
//   warnings    the warnings logged since the last call
//   quit        ends the app the way its own Qt.quit() does
//
// A target is the objectName of an item (the first one that shows, as in
// a scenario) or {"text": "..."} for an item without a name.

#pragma once

#include <QJsonObject>
#include <QObject>

#include <functional>

class QPointingDevice;
class QQuickItem;
class QQuickWindow;

namespace QuickUiTest::Remote {

constexpr int protocolVersion = 1;

class Controller : public QObject
{
public:
    using Reply = std::function<void(const QJsonObject &)>;

    explicit Controller(QObject *parent = nullptr);

    // Runs one command on the app's window and answers through reply,
    // exactly once: at once, or for wait and scroll when the app got
    // there and for drag when the finger is up. The caller sends the next
    // command after the answer.
    void run(const QJsonObject &request, const Reply &reply);

private:
    QJsonObject hello() const;
    QJsonObject tree(QQuickWindow *window, const QJsonObject &request) const;
    QJsonObject press(QQuickWindow *window, const QJsonObject &request, bool finger);
    void drag(QQuickWindow *window, const QJsonObject &request, const Reply &reply);
    QJsonObject get(QQuickWindow *window, const QJsonObject &request) const;
    void wait(const QJsonObject &request, const Reply &reply);
    void scroll(QQuickWindow *window, const QJsonObject &request, const Reply &reply);
    QJsonObject screenshot(QQuickWindow *window) const;

    QPointingDevice *m_finger = nullptr;
    // Between a drag's press and its release.
    bool m_dragging = false;
};

} // namespace QuickUiTest::Remote
