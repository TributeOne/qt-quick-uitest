// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "controller.h"

#include "messagelog.h"

#include "quickuitest/itemsearch.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QMetaProperty>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScreen>
#include <QSysInfo>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <memory>

namespace QuickUiTest::Remote {

namespace {

// A tree an agent reads is short; this bounds one of a page with a
// thousand rows.
constexpr int itemsAtMost = 1000;
constexpr int pollInterval = 20;
constexpr int defaultTimeout = 5000;
// How long a scrolled area may take to rest.
constexpr int restTimeout = 2000;
constexpr int defaultDragDuration = 300;
// A drag is a finger's: longer than this, on its way or resting at its
// end, is a mistake, and the controller waits for the answer.
constexpr int dragTimeAtMost = 10000;

QJsonObject success()
{
    return { { QStringLiteral("ok"), true } };
}

QJsonObject failure(const QString &type, const QString &message)
{
    return { { QStringLiteral("ok"), false },
             { QStringLiteral("error"),
               QJsonObject{ { QStringLiteral("type"), type },
                            { QStringLiteral("message"), message } } } };
}

// The app's window: the first Qt Quick window that shows, else the first.
QQuickWindow *appWindow()
{
    QQuickWindow *first = nullptr;
    const QList<QWindow *> windows = QGuiApplication::topLevelWindows();
    for (QWindow *window : windows) {
        auto *quickWindow = qobject_cast<QQuickWindow *>(window);
        if (!quickWindow)
            continue;
        if (quickWindow->isVisible())
            return quickWindow;
        if (!first)
            first = quickWindow;
    }
    return first;
}

// The text an item shows, by the names Qt Quick's own types give it.
QString textOf(const QQuickItem *item)
{
    for (const char *name : { "text", "title", "label" }) {
        const QVariant value = item->property(name);
        if (value.typeId() == QMetaType::QString && !value.toString().isEmpty())
            return value.toString();
    }
    return {};
}

// The type's name as QML says it: "Text" for QQuickText, "Main" for
// Main_QMLTYPE_3.
QString typeOf(const QQuickItem *item)
{
    QString name = QString::fromLatin1(item->metaObject()->className());
    for (const QLatin1String suffix : { QLatin1String("_QMLTYPE_"), QLatin1String("_QML_") }) {
        const qsizetype at = name.indexOf(suffix);
        if (at > 0)
            name.truncate(at);
    }
    if (name.startsWith(QLatin1String("QQuick")))
        name.remove(0, 6);
    return name;
}

// What the item says of itself to assistive technology (Accessible.name,
// Accessible.role), where the app set it. The attached object is a child
// of the item; its type is not public.
QObject *accessibleOf(const QQuickItem *item)
{
    const QObjectList children = item->children();
    for (QObject *child : children) {
        if (child->inherits("QQuickAccessibleAttached"))
            return child;
    }
    return nullptr;
}

QRectF rectInWindow(const QQuickItem *item)
{
    return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
}

// Whether a finger could reach point (in the window): inside the window
// and inside every ancestor of item that clips.
bool pointShows(const QQuickItem *item, const QPointF &point)
{
    const QQuickWindow *window = item->window();
    if (!window || !QRectF(0, 0, window->width(), window->height()).contains(point))
        return false;
    for (const QQuickItem *parent = item->parentItem(); parent; parent = parent->parentItem()) {
        if (parent->clip() && !rectInWindow(parent).contains(point))
            return false;
    }
    return true;
}

bool onScreen(const QQuickItem *item)
{
    return item->isVisible() && item->width() > 0 && item->height() > 0
            && pointShows(item, rectInWindow(item).center());
}

// Whether a press on the item is taken by it: it accepts the mouse or
// touch, or holds a pointer handler.
bool takesPointer(const QQuickItem *item)
{
    if (!item->isEnabled())
        return false;
    // A Text accepts the mouse for the links it may hold, and lets every
    // other press through to what lies under it.
    if (item->inherits("QQuickText"))
        return false;
    if (item->acceptedMouseButtons() != Qt::NoButton || item->acceptTouchEvents())
        return true;
    const QObjectList children = item->children();
    for (const QObject *child : children) {
        if (child->inherits("QQuickPointerHandler") && child->property("enabled").toBool())
            return true;
    }
    return false;
}

// The item under item, or item itself, that takes a press at point (in
// the window): the one drawn on top. Null when none does.
const QQuickItem *takerAt(const QQuickItem *item, const QPointF &point)
{
    if (!item->isVisible())
        return nullptr;
    const bool inside = item->contains(item->mapFromScene(point));
    if (item->clip() && !inside)
        return nullptr;
    QList<QQuickItem *> children = item->childItems();
    std::stable_sort(children.begin(), children.end(),
                     [](const QQuickItem *a, const QQuickItem *b) { return a->z() < b->z(); });
    for (auto child = children.crbegin(); child != children.crend(); ++child) {
        if (const QQuickItem *taker = takerAt(*child, point))
            return taker;
    }
    return inside && takesPointer(item) ? item : nullptr;
}

bool isWithin(const QQuickItem *item, const QQuickItem *ancestor)
{
    for (; item; item = item->parentItem()) {
        if (item == ancestor)
            return true;
    }
    return false;
}

// The item that takes a press at point instead of item: one drawn over it,
// a bar over the end of a page, say. Null when the press reaches item, and
// also when nothing in item takes a press at all: a label is tapped for
// what lies around it.
const QQuickItem *coverOf(const QQuickItem *item, const QPointF &point)
{
    const QQuickWindow *window = item->window();
    const QQuickItem *taker = window ? takerAt(window->contentItem(), point) : nullptr;
    if (!taker || isWithin(taker, item) || !takerAt(item, point))
        return nullptr;
    return taker;
}

QString nameOrType(const QQuickItem *item)
{
    return item->objectName().isEmpty() ? QStringLiteral("a ") + typeOf(item)
                                        : QStringLiteral("the item named ") + item->objectName();
}

QJsonObject describe(const QQuickItem *item)
{
    QJsonObject description;
    if (!item->objectName().isEmpty())
        description.insert(QStringLiteral("objectName"), item->objectName());
    description.insert(QStringLiteral("type"), typeOf(item));
    const QString text = textOf(item);
    if (!text.isEmpty())
        description.insert(QStringLiteral("text"), text);
    description.insert(QStringLiteral("enabled"), item->isEnabled());
    const QRectF rect = rectInWindow(item);
    description.insert(QStringLiteral("x"), std::round(rect.x()));
    description.insert(QStringLiteral("y"), std::round(rect.y()));
    description.insert(QStringLiteral("width"), std::round(rect.width()));
    description.insert(QStringLiteral("height"), std::round(rect.height()));
    const bool shows = onScreen(item);
    description.insert(QStringLiteral("onScreen"), shows);
    if (shows && coverOf(item, rect.center()))
        description.insert(QStringLiteral("covered"), true);
    const QVariant checked = item->property("checked");
    if (checked.typeId() == QMetaType::Bool)
        description.insert(QStringLiteral("checked"), checked.toBool());
    const QVariant value = item->property("value");
    if (value.isValid() && value.canConvert<double>() && value.typeId() != QMetaType::QString)
        description.insert(QStringLiteral("value"), value.toDouble());
    if (const QObject *accessible = accessibleOf(item)) {
        const QString name = accessible->property("name").toString();
        if (!name.isEmpty())
            description.insert(QStringLiteral("accessibleName"), name);
        const int at = accessible->metaObject()->indexOfProperty("role");
        if (at >= 0) {
            const QMetaProperty role = accessible->metaObject()->property(at);
            const char *key = role.isEnumType()
                    ? role.enumerator().valueToKey(role.read(accessible).toInt())
                    : nullptr;
            if (key && qstrcmp(key, "NoRole") != 0)
                description.insert(QStringLiteral("role"), QString::fromLatin1(key));
        }
    }
    return description;
}

// Worth a line in the tree: an item a controller can name or read.
bool noteworthy(const QQuickItem *item)
{
    if (!item->objectName().isEmpty() || !textOf(item).isEmpty())
        return true;
    const QObject *accessible = accessibleOf(item);
    return accessible && !accessible->property("name").toString().isEmpty();
}

struct TreeQuery
{
    bool all = false;
    int depth = -1;
    int left = itemsAtMost;
};

// The visible items under parent as a list of descriptions. An item that
// is not listed passes its listed descendants up to the next listed
// ancestor, so the nesting of what is listed stays.
QJsonArray describeChildren(const QQuickItem *parent, TreeQuery &query, int level)
{
    QJsonArray list;
    const QList<QQuickItem *> children = parent->childItems();
    for (const QQuickItem *child : children) {
        if (!child->isVisible() || query.left <= 0)
            continue;
        if (!query.all && !noteworthy(child)) {
            const QJsonArray below = describeChildren(child, query, level);
            for (const QJsonValue &entry : below)
                list.append(entry);
            continue;
        }
        --query.left;
        QJsonObject description = describe(child);
        if (query.depth < 0 || level < query.depth) {
            const QJsonArray below = describeChildren(child, query, level + 1);
            if (!below.isEmpty())
                description.insert(QStringLiteral("children"), below);
        }
        list.append(description);
    }
    return list;
}

void collectVisible(QQuickItem *parent, QList<QQuickItem *> &found)
{
    const QList<QQuickItem *> children = parent->childItems();
    for (QQuickItem *child : children) {
        if (!child->isVisible())
            continue;
        found.append(child);
        collectVisible(child, found);
    }
}

QString nameForMessage(const QJsonValue &target)
{
    if (target.isString())
        return QStringLiteral("named ") + target.toString();
    return QStringLiteral("with the text \"")
            + target.toObject().value(QStringLiteral("text")).toString() + QLatin1Char('"');
}

// The item a target names; null with *error set when there is none or,
// for a text, more than one.
QQuickItem *resolve(QQuickWindow *window, const QJsonValue &target, QJsonObject *error)
{
    if (target.isString() && !target.toString().isEmpty()) {
        if (QQuickItem *item = firstShowing(itemsNamed(window->contentItem(), target.toString())))
            return item;
        *error = failure(QStringLiteral("NotFound"),
                         QStringLiteral("No item ") + nameForMessage(target));
        return nullptr;
    }
    const QString text = target.toObject().value(QStringLiteral("text")).toString();
    if (text.isEmpty()) {
        *error = failure(QStringLiteral("BadRequest"),
                         QStringLiteral("A target is an objectName or {\"text\": \"...\"}."));
        return nullptr;
    }
    QList<QQuickItem *> visible;
    collectVisible(window->contentItem(), visible);
    QList<QQuickItem *> matches;
    for (QQuickItem *item : std::as_const(visible)) {
        if (textOf(item) == text)
            matches.append(item);
    }
    // A button and the label inside it show one text: the outer one is
    // meant, the inner one lies in it.
    for (qsizetype i = matches.size() - 1; i >= 0; --i) {
        for (const QQuickItem *parent = matches.at(i)->parentItem(); parent;
             parent = parent->parentItem()) {
            if (matches.contains(const_cast<QQuickItem *>(parent))) {
                matches.removeAt(i);
                break;
            }
        }
    }
    if (matches.size() == 1)
        return matches.first();
    if (matches.isEmpty()) {
        *error = failure(QStringLiteral("NotFound"),
                         QStringLiteral("No visible item ") + nameForMessage(target));
        return nullptr;
    }
    QJsonArray listed;
    for (const QQuickItem *item : std::as_const(matches))
        listed.append(describe(item));
    *error = failure(QStringLiteral("Ambiguous"),
                     QString::number(matches.size()) + QStringLiteral(" visible items ")
                             + nameForMessage(target));
    QJsonObject detail = error->value(QStringLiteral("error")).toObject();
    detail.insert(QStringLiteral("matches"), listed);
    error->insert(QStringLiteral("error"), detail);
    return nullptr;
}

// Where a pointer goes down for a request: in the target's middle or at
// "x", "y" inside it.
struct PressPlace
{
    QPoint point;
    // The item that is there to take the press; empty when none is.
    QString hit;
};

// The place a request's press goes to; false with *error set, of the
// given type, when the target cannot be reached there. As a scenario's
// click: the pointer reaches only what shows, is enabled and has a size.
bool findPressPlace(QQuickWindow *window, const QJsonObject &request, const QString &type,
                    PressPlace *place, QJsonObject *error)
{
    const QJsonValue target = request.value(QStringLiteral("target"));
    const QQuickItem *item = resolve(window, target, error);
    if (!item)
        return false;
    const QString what = QStringLiteral("The item ") + nameForMessage(target);
    if (!item->isVisible()) {
        *error = failure(type, what + QStringLiteral(" is not visible."));
        return false;
    }
    if (!item->isEnabled()) {
        *error = failure(type, what + QStringLiteral(" is not enabled."));
        return false;
    }
    if (item->width() <= 0 || item->height() <= 0) {
        *error = failure(type, what + QStringLiteral(" has no size."));
        return false;
    }
    const QPointF inItem(request.value(QStringLiteral("x")).toDouble(item->width() / 2),
                         request.value(QStringLiteral("y")).toDouble(item->height() / 2));
    const QPointF inWindow = item->mapToScene(inItem);
    if (!pointShows(item, inWindow)) {
        *error = failure(type,
                         what
                                 + QStringLiteral(" lies outside of what the window shows;"
                                                  " scroll it into view first."));
        return false;
    }
    place->point = inWindow.toPoint();
    // Named now: the press may be the end of the item.
    const QQuickItem *taker = takerAt(window->contentItem(), place->point);
    place->hit = !taker                     ? QString()
            : taker->objectName().isEmpty() ? typeOf(taker)
                                            : taker->objectName();
    if (!request.value(QStringLiteral("force")).toBool()) {
        if (const QQuickItem *cover = coverOf(item, place->point)) {
            *error = failure(
                    QStringLiteral("Covered"),
                    what + QStringLiteral(" is covered there by ") + nameOrType(cover)
                            + QStringLiteral(", which would take the press; scroll further"
                                             " (scroll takes a margin) or press elsewhere."));
            return false;
        }
    }
    return true;
}

QQuickItem *flickableAbove(QQuickItem *item)
{
    for (QQuickItem *parent = item->parentItem(); parent; parent = parent->parentItem()) {
        if (parent->inherits("QQuickFlickable"))
            return parent;
    }
    return nullptr;
}

// Sets one axis of a scrolling area's position inside what the area
// allows. axis is "X" or "Y".
void setContentPosition(QQuickItem *flickable, const char *axis, qreal wanted)
{
    const bool vertical = axis[0] == 'Y';
    const QByteArray position = QByteArray("content") + axis;
    const qreal origin = flickable->property(vertical ? "originY" : "originX").toReal();
    const qreal before = flickable->property(vertical ? "topMargin" : "leftMargin").toReal();
    const qreal after = flickable->property(vertical ? "bottomMargin" : "rightMargin").toReal();
    const qreal content = flickable->property(vertical ? "contentHeight" : "contentWidth").toReal();
    const qreal view = vertical ? flickable->height() : flickable->width();
    const qreal least = origin - before;
    const qreal most = std::max(least, origin + content - view + after);
    flickable->setProperty(position.constData(), std::clamp(wanted, least, most));
}

// Moves the area so that it shows item: as little as needed, the item's
// start first when the item is larger than the area.
void bringIntoView(QQuickItem *flickable, const QQuickItem *item, qreal margin)
{
    const auto *content = flickable->property("contentItem").value<QQuickItem *>();
    if (!content)
        return;
    const QRectF rect = item->mapRectToItem(content, QRectF(0, 0, item->width(), item->height()))
                                .adjusted(-margin, -margin, margin, margin);
    const qreal y = flickable->property("contentY").toReal();
    if (rect.top() < y || rect.height() > flickable->height())
        setContentPosition(flickable, "Y", rect.top());
    else if (rect.bottom() > y + flickable->height())
        setContentPosition(flickable, "Y", rect.bottom() - flickable->height());
    const qreal x = flickable->property("contentX").toReal();
    if (rect.left() < x || rect.width() > flickable->width())
        setContentPosition(flickable, "X", rect.left());
    else if (rect.right() > x + flickable->width())
        setContentPosition(flickable, "X", rect.right() - flickable->width());
}

} // namespace

Controller::Controller(QObject *parent) : QObject(parent) { }

void Controller::run(const QJsonObject &request, const Reply &reply)
{
    const QString command = request.value(QStringLiteral("cmd")).toString();
    if (command == QLatin1String("hello")) {
        reply(hello());
        return;
    }
    if (command == QLatin1String("warnings")) {
        QJsonObject answer = success();
        answer.insert(QStringLiteral("warnings"), takeMessages());
        reply(answer);
        return;
    }
    if (command == QLatin1String("quit")) {
        reply(success());
        // After the answer is on its way.
        QTimer::singleShot(0, QCoreApplication::instance(), &QCoreApplication::quit);
        return;
    }
    if (command == QLatin1String("wait")) {
        wait(request, reply);
        return;
    }
    // There is one finger, and it is on its way.
    if (m_dragging && (command == QLatin1String("tap") || command == QLatin1String("drag"))) {
        reply(failure(QStringLiteral("Busy"),
                      QStringLiteral("A drag is on its way; send the next command after"
                                     " its answer.")));
        return;
    }
    QQuickWindow *window = appWindow();
    if (!window) {
        reply(failure(QStringLiteral("NoWindow"),
                      QStringLiteral("The app has no Qt Quick window.")));
        return;
    }
    if (command == QLatin1String("tree"))
        reply(tree(window, request));
    else if (command == QLatin1String("tap"))
        reply(press(window, request, true));
    else if (command == QLatin1String("click"))
        reply(press(window, request, false));
    else if (command == QLatin1String("drag"))
        drag(window, request, reply);
    else if (command == QLatin1String("get"))
        reply(get(window, request));
    else if (command == QLatin1String("scroll"))
        scroll(window, request, reply);
    else if (command == QLatin1String("screenshot"))
        reply(screenshot(window));
    else
        reply(failure(QStringLiteral("UnknownCommand"), QStringLiteral("No command ") + command));
}

QJsonObject Controller::hello() const
{
    QJsonObject answer = success();
    answer.insert(QStringLiteral("protocol"), protocolVersion);
    answer.insert(QStringLiteral("app"), QCoreApplication::applicationName());
    answer.insert(QStringLiteral("platform"), QGuiApplication::platformName());
    answer.insert(QStringLiteral("os"), QSysInfo::productType());
    if (const QQuickWindow *window = appWindow()) {
        answer.insert(QStringLiteral("window"),
                      QJsonObject{ { QStringLiteral("title"), window->title() },
                                   { QStringLiteral("width"), window->width() },
                                   { QStringLiteral("height"), window->height() },
                                   { QStringLiteral("pixelRatio"), window->devicePixelRatio() },
                                   { QStringLiteral("visible"), window->isVisible() } });
    }
    return answer;
}

QJsonObject Controller::tree(QQuickWindow *window, const QJsonObject &request) const
{
    QQuickItem *root = window->contentItem();
    if (request.contains(QStringLiteral("root"))) {
        QJsonObject error;
        root = resolve(window, request.value(QStringLiteral("root")), &error);
        if (!root)
            return error;
    }
    QJsonObject answer = success();
    const QString name = request.value(QStringLiteral("name")).toString();
    const QString prefix = request.value(QStringLiteral("prefix")).toString();
    if (!name.isEmpty() || !prefix.isEmpty()) {
        // By name: a flat list, in drawing order.
        QList<QQuickItem *> visible;
        collectVisible(root, visible);
        QJsonArray list;
        for (const QQuickItem *item : std::as_const(visible)) {
            const QString itemName = item->objectName();
            const bool matches = name.isEmpty() ? itemName.startsWith(prefix) : itemName == name;
            if (!matches)
                continue;
            if (list.size() == itemsAtMost) {
                answer.insert(QStringLiteral("truncated"), true);
                break;
            }
            list.append(describe(item));
        }
        answer.insert(QStringLiteral("items"), list);
        return answer;
    }
    TreeQuery query;
    query.all = request.value(QStringLiteral("all")).toBool();
    query.depth = request.value(QStringLiteral("depth")).toInt(-1);
    answer.insert(QStringLiteral("items"), describeChildren(root, query, 0));
    if (query.left <= 0)
        answer.insert(QStringLiteral("truncated"), true);
    return answer;
}

QJsonObject Controller::press(QQuickWindow *window, const QJsonObject &request, bool finger)
{
    PressPlace place;
    QJsonObject error;
    const QString type = finger ? QStringLiteral("TapFailed") : QStringLiteral("ClickFailed");
    if (!findPressPlace(window, request, type, &place, &error))
        return error;
    const QPoint point = place.point;
    if (finger) {
        if (!m_finger)
            m_finger = QTest::createTouchDevice();
        QTest::touchEvent(window, m_finger).press(0, point, window);
        QTest::touchEvent(window, m_finger).release(0, point, window);
    } else {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    }
    QJsonObject answer = success();
    answer.insert(QStringLiteral("x"), point.x());
    answer.insert(QStringLiteral("y"), point.y());
    // Who was there to take it, for a caller that pressed a label.
    if (!place.hit.isEmpty())
        answer.insert(QStringLiteral("hit"), place.hit);
    return answer;
}

void Controller::drag(QQuickWindow *window, const QJsonObject &request, const Reply &reply)
{
    const QPoint way(qRound(request.value(QStringLiteral("dx")).toDouble()),
                     qRound(request.value(QStringLiteral("dy")).toDouble()));
    const int duration = request.value(QStringLiteral("duration")).toInt(defaultDragDuration);
    const int hold = request.value(QStringLiteral("hold")).toInt(0);
    if (way.isNull() || duration < 1 || duration > dragTimeAtMost || hold < 0
        || hold > dragTimeAtMost) {
        reply(failure(QStringLiteral("BadRequest"),
                      QStringLiteral("drag takes a target and the way of the finger in pixels,"
                                     " dx and dy, at least one of them not 0; a duration of 1"
                                     " to %1 ms and a hold of 0 to %1 ms.")
                              .arg(dragTimeAtMost)));
        return;
    }
    PressPlace place;
    QJsonObject error;
    if (!findPressPlace(window, request, QStringLiteral("DragFailed"), &place, &error)) {
        reply(error);
        return;
    }
    const QPoint from = place.point;
    const QPoint to = from + way;
    // The finger goes straight and starts inside: with its end inside, the
    // whole way is. A touch outside of the window is none a finger can make.
    if (!QRect(0, 0, window->width(), window->height()).contains(to)) {
        reply(failure(QStringLiteral("DragFailed"),
                      QStringLiteral("The finger would leave the window: its way ends at %1, %2,"
                                     " and the window is %3 by %4 pixels.")
                              .arg(to.x())
                              .arg(to.y())
                              .arg(window->width())
                              .arg(window->height())));
        return;
    }
    if (!m_finger)
        m_finger = QTest::createTouchDevice();
    m_dragging = true;
    // Every event is sent without Qt Test running the event loop for it:
    // the loop runs between two moves, where the app renders its frames,
    // and no timer of this drag fires inside a move.
    QTest::touchEvent(window, m_finger, false).press(0, from, window).commit(false);

    // Lifts the finger and answers; without the window there is nothing to
    // lift it from.
    const QPointer<QQuickWindow> shown = window;
    auto moves = std::make_shared<int>(0);
    const auto lift = [this, shown, from, to, moves, reply, hit = place.hit] {
        m_dragging = false;
        if (!shown) {
            reply(failure(QStringLiteral("NoWindow"),
                          QStringLiteral("The window went away during the drag.")));
            return;
        }
        QTest::touchEvent(shown, m_finger, false).release(0, to, shown).commit(false);
        QJsonObject answer = success();
        answer.insert(QStringLiteral("fromX"), from.x());
        answer.insert(QStringLiteral("fromY"), from.y());
        answer.insert(QStringLiteral("toX"), to.x());
        answer.insert(QStringLiteral("toY"), to.y());
        answer.insert(QStringLiteral("moves"), *moves);
        if (!hit.isEmpty())
            answer.insert(QStringLiteral("hit"), hit);
        reply(answer);
    };

    // One move a frame of the display, each where the finger is by the
    // clock: an item takes its speed from the way and the time between two
    // moves, and a frame that came late must not slow the finger down.
    const qreal rate = window->screen() ? window->screen()->refreshRate() : 0;
    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();
    auto last = std::make_shared<QPoint>(from);
    auto *timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    connect(timer, &QTimer::timeout, timer,
            [this, timer, shown, from, to, duration, hold, elapsed, last, moves, lift] {
                const qreal part = shown ? qreal(elapsed->nsecsElapsed()) / (duration * 1e6) : 1;
                // The last move is the end of the way itself.
                const QPoint point =
                        part >= 1 ? to : (QPointF(from) + QPointF(to - from) * part).toPoint();
                // A finger that did not get on by a pixel says nothing.
                if (shown && point != *last) {
                    QTest::touchEvent(shown, m_finger, false).move(0, point, shown).commit(false);
                    *last = point;
                    ++*moves;
                }
                if (part < 1)
                    return;
                timer->stop();
                timer->deleteLater();
                // Lifted in the move, the finger flings what it dragged;
                // resting first, it leaves it where it is.
                if (hold > 0 && shown)
                    QTimer::singleShot(hold, Qt::PreciseTimer, this, lift);
                else
                    lift();
            });
    timer->start(rate > 0 ? std::max(1, qRound(1000 / rate)) : 16);
}

QJsonObject Controller::get(QQuickWindow *window, const QJsonObject &request) const
{
    const QObject *object = window;
    if (request.contains(QStringLiteral("target"))) {
        QJsonObject error;
        object = resolve(window, request.value(QStringLiteral("target")), &error);
        if (!object)
            return error;
    }
    const QString property = request.value(QStringLiteral("property")).toString();
    const QVariant value = object->property(property.toUtf8().constData());
    if (!value.isValid())
        return failure(QStringLiteral("NoProperty"), QStringLiteral("No property ") + property);
    QJsonObject answer = success();
    QJsonValue json = QJsonValue::fromVariant(value);
    // What JSON cannot say (a color, a font, an object) goes as its text.
    if (json.isNull() && !value.isNull())
        json = value.toString();
    answer.insert(QStringLiteral("value"), json);
    return answer;
}

void Controller::wait(const QJsonObject &request, const Reply &reply)
{
    const QJsonValue target = request.value(QStringLiteral("target"));
    const QString state =
            request.value(QStringLiteral("state")).toString(QStringLiteral("visible"));
    const QString property = request.value(QStringLiteral("property")).toString();
    const QJsonValue wanted = request.value(QStringLiteral("value"));
    const int timeout = request.value(QStringLiteral("timeout")).toInt(defaultTimeout);
    const bool knownState = state == QLatin1String("visible") || state == QLatin1String("exists")
            || state == QLatin1String("gone");
    if (!knownState || (target.isUndefined() && property.isEmpty())) {
        reply(failure(QStringLiteral("BadRequest"),
                      QStringLiteral("wait takes a target with the state visible, exists or gone,"
                                     " or a property with a value.")));
        return;
    }

    // Whether it holds now, and in *seen what was there instead.
    const auto holds = [target, state, property, wanted](QString *seen) {
        QQuickWindow *window = appWindow();
        if (!window) {
            *seen = QStringLiteral("the app has no window");
            return false;
        }
        const QObject *object = window;
        if (!target.isUndefined()) {
            QJsonObject error;
            const QQuickItem *item = resolve(window, target, &error);
            if (property.isEmpty()) {
                if (state == QLatin1String("gone")) {
                    *seen = QStringLiteral("it is still visible");
                    return !item || !item->isVisible();
                }
                if (!item)
                    *seen = QStringLiteral("there is no such item");
                else
                    *seen = QStringLiteral("it is not visible");
                return item && (state == QLatin1String("exists") || item->isVisible());
            }
            if (!item) {
                *seen = QStringLiteral("there is no such item");
                return false;
            }
            object = item;
        }
        const QVariant value = object->property(property.toUtf8().constData());
        QJsonValue json = QJsonValue::fromVariant(value);
        if (json.isNull() && !value.isNull())
            json = value.toString();
        *seen = property + QStringLiteral(" is ")
                + (json.isString() ? json.toString() : json.toVariant().toString());
        return value.isValid() && json == wanted;
    };

    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();
    auto *timer = new QTimer(this);
    const auto check = [timer, elapsed, holds, reply, timeout] {
        QString seen;
        if (holds(&seen)) {
            QJsonObject answer = success();
            answer.insert(QStringLiteral("waited"), elapsed->elapsed());
            timer->deleteLater();
            reply(answer);
        } else if (elapsed->elapsed() >= timeout) {
            timer->deleteLater();
            reply(failure(QStringLiteral("Timeout"),
                          QStringLiteral("Not reached within ") + QString::number(timeout)
                                  + QStringLiteral(" ms: ") + seen + QLatin1Char('.')));
        } else {
            return false;
        }
        return true;
    };
    if (check())
        return;
    connect(timer, &QTimer::timeout, timer, [timer, check] {
        if (check())
            timer->stop();
    });
    timer->start(pollInterval);
}

void Controller::scroll(QQuickWindow *window, const QJsonObject &request, const Reply &reply)
{
    QQuickItem *target = nullptr;
    if (request.contains(QStringLiteral("target"))) {
        QJsonObject error;
        target = resolve(window, request.value(QStringLiteral("target")), &error);
        if (!target) {
            reply(error);
            return;
        }
    }
    QQuickItem *moved = nullptr;
    if (request.contains(QStringLiteral("by"))) {
        // An amount: the named area or the one around the named item, else
        // the first scrolling area that shows.
        if (target) {
            moved = target->inherits("QQuickFlickable") ? target : flickableAbove(target);
        } else {
            QList<QQuickItem *> visible;
            collectVisible(window->contentItem(), visible);
            for (QQuickItem *item : std::as_const(visible)) {
                if (item->inherits("QQuickFlickable") && onScreen(item)) {
                    moved = item;
                    break;
                }
            }
        }
        if (moved) {
            setContentPosition(moved, "Y",
                               moved->property("contentY").toReal()
                                       + request.value(QStringLiteral("by")).toDouble());
        }
    } else if (target) {
        // Into view: every scrolling area around the item, the inner one
        // first.
        for (QQuickItem *area = flickableAbove(target); area; area = flickableAbove(area)) {
            bringIntoView(area, target, request.value(QStringLiteral("margin")).toDouble());
            if (!moved)
                moved = area;
        }
    } else {
        reply(failure(
                QStringLiteral("BadRequest"),
                QStringLiteral("scroll takes a target (into view), an amount \"by\", or both.")));
        return;
    }
    if (!moved) {
        reply(failure(QStringLiteral("NoScrollArea"),
                      QStringLiteral("There is no scrolling area to move.")));
        return;
    }

    // Answers once the area rests: not moving, and where it was a moment
    // ago. A list may still create rows and correct its place.
    const QPointer<QQuickItem> area = moved;
    const QPointer<QQuickItem> wanted = target;
    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();
    auto last = std::make_shared<QPointF>(qQNaN(), qQNaN());
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, timer, [timer, area, wanted, elapsed, last, reply] {
        if (!area) {
            timer->deleteLater();
            reply(failure(QStringLiteral("NoScrollArea"),
                          QStringLiteral("The scrolling area went away.")));
            return;
        }
        const QPointF now(area->property("contentX").toReal(), area->property("contentY").toReal());
        const bool rests = !area->property("moving").toBool() && now == *last;
        *last = now;
        if (!rests && elapsed->elapsed() < restTimeout)
            return;
        timer->deleteLater();
        QJsonObject answer = success();
        answer.insert(QStringLiteral("contentX"), now.x());
        answer.insert(QStringLiteral("contentY"), now.y());
        if (wanted) {
            const bool shows = onScreen(wanted);
            answer.insert(QStringLiteral("onScreen"), shows);
            if (shows && coverOf(wanted, rectInWindow(wanted).center()))
                answer.insert(QStringLiteral("covered"), true);
        }
        reply(answer);
    });
    timer->start(pollInterval);
}

QJsonObject Controller::screenshot(QQuickWindow *window) const
{
    const QImage image = window->grabWindow();
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    if (image.isNull() || !image.save(&buffer, "PNG"))
        return failure(QStringLiteral("NoPicture"), QStringLiteral("The window gave no picture."));
    QJsonObject answer = success();
    answer.insert(QStringLiteral("format"), QStringLiteral("png"));
    answer.insert(QStringLiteral("width"), image.width());
    answer.insert(QStringLiteral("height"), image.height());
    answer.insert(QStringLiteral("pixelRatio"), image.devicePixelRatio());
    answer.insert(QStringLiteral("data"), QString::fromLatin1(png.toBase64()));
    return answer;
}

} // namespace QuickUiTest::Remote
