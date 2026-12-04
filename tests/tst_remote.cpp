// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

// The receiver of a remote controller on a small window of the test's own
// (tests/remote/Page.qml): what each command answers and does, and one
// round through the line server.

#include "quickuitestremote/controller.h"
#include "quickuitestremote/messagelog.h"
#include "quickuitestremote/remote.h"
#include "quickuitestremote/server.h"

#include <QColor>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>

using QuickUiTest::Remote::Controller;

class tst_Remote : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void helloNamesTheWindow();
    void theTreeListsWhatCanBeNamedOrRead();
    void theTreeByPrefixIsFlat();
    void aTapIsAFingerAndAClickTheMouse();
    void aPressNeedsAnItemThatCanBeReached();
    void aTargetByTextIsTheOneItemThatShowsIt();
    void getReadsAPropertyOfAnItemOrTheWindow();
    void waitAnswersWhenItHoldsOrAfterItsTimeout();
    void scrollBringsAnItemIntoView();
    void scrollMovesByAnAmountWithinBounds();
    void aPressOnACoveredItemIsRefused();
    void aScreenshotIsThePngOfTheWindow();
    void warningsAreTakenOnce();
    void anUnknownCommandIsRefused();
    void theServerAnswersLineByLine();

private:
    // Runs one command and waits for its answer.
    QJsonObject run(const QJsonObject &request);
    QJsonObject error(const QJsonObject &answer) const
    {
        return answer.value(QStringLiteral("error")).toObject();
    }
    QJsonObject named(const QJsonArray &items, const QString &objectName) const;

    QQmlApplicationEngine m_engine;
    QQuickWindow *m_window = nullptr;
    Controller m_controller;
};

QJsonObject tst_Remote::run(const QJsonObject &request)
{
    bool answered = false;
    QJsonObject answer;
    m_controller.run(request, [&](const QJsonObject &result) {
        answer = result;
        answered = true;
    });
    if (!QTest::qWaitFor([&] { return answered; }, 10000))
        return { { QStringLiteral("ok"), false }, { QStringLiteral("unanswered"), true } };
    return answer;
}

QJsonObject tst_Remote::named(const QJsonArray &items, const QString &objectName) const
{
    for (const QJsonValue &entry : items) {
        const QJsonObject item = entry.toObject();
        if (item.value(QStringLiteral("objectName")).toString() == objectName)
            return item;
        const QJsonObject below =
                named(item.value(QStringLiteral("children")).toArray(), objectName);
        if (!below.isEmpty())
            return below;
    }
    return {};
}

void tst_Remote::initTestCase()
{
    m_engine.load(QUrl::fromLocalFile(QStringLiteral(REMOTE_TEST_PAGE)));
    QCOMPARE(m_engine.rootObjects().size(), 1);
    m_window = qobject_cast<QQuickWindow *>(m_engine.rootObjects().constFirst());
    QVERIFY(m_window);
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
}

void tst_Remote::init()
{
    m_window->setProperty("presses", 0);
    m_window->setProperty("lastPointer", QString());
    m_window->setProperty("barPresses", 0);
    m_window->findChild<QObject *>(QStringLiteral("page"))->setProperty("contentY", 0);
    m_window->findChild<QObject *>(QStringLiteral("toggle"))->setProperty("checked", false);
    run({ { QStringLiteral("cmd"), QStringLiteral("warnings") } });
}

void tst_Remote::helloNamesTheWindow()
{
    const QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("hello") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("protocol")).toInt(), 1);
    const QJsonObject window = answer.value(QStringLiteral("window")).toObject();
    QCOMPARE(window.value(QStringLiteral("title")).toString(), QStringLiteral("Remote page"));
    QCOMPARE(window.value(QStringLiteral("width")).toInt(), 320);
    QCOMPARE(window.value(QStringLiteral("height")).toInt(), 400);
}

void tst_Remote::theTreeListsWhatCanBeNamedOrRead()
{
    const QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("tree") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    const QJsonArray items = answer.value(QStringLiteral("items")).toArray();

    const QJsonObject button = named(items, QStringLiteral("button"));
    QCOMPARE(button.value(QStringLiteral("type")).toString(), QStringLiteral("Rectangle"));
    QCOMPARE(button.value(QStringLiteral("x")).toInt(), 20);
    QCOMPARE(button.value(QStringLiteral("y")).toInt(), 10);
    QCOMPARE(button.value(QStringLiteral("width")).toInt(), 120);
    QCOMPARE(button.value(QStringLiteral("height")).toInt(), 40);
    QCOMPARE(button.value(QStringLiteral("enabled")).toBool(), true);
    QCOMPARE(button.value(QStringLiteral("onScreen")).toBool(), true);
    QCOMPARE(button.value(QStringLiteral("accessibleName")).toString(),
             QStringLiteral("Count a press"));
    QCOMPARE(button.value(QStringLiteral("role")).toString(), QStringLiteral("Button"));
    // The label inside it has no name but a text.
    const QJsonArray inButton = button.value(QStringLiteral("children")).toArray();
    QCOMPARE(inButton.size(), 1);
    QCOMPARE(inButton.first().toObject().value(QStringLiteral("text")).toString(),
             QStringLiteral("Press"));

    QCOMPARE(named(items, QStringLiteral("off")).value(QStringLiteral("enabled")).toBool(), false);
    // What a hidden page holds is not listed.
    QVERIFY(named(items, QStringLiteral("hiddenLabel")).isEmpty());

    // Below the fold: there, in window coordinates, and not on screen.
    const QJsonObject toggle = named(items, QStringLiteral("toggle"));
    QCOMPARE(toggle.value(QStringLiteral("y")).toInt(), 960);
    QCOMPARE(toggle.value(QStringLiteral("onScreen")).toBool(), false);
    QCOMPARE(toggle.value(QStringLiteral("checked")).toBool(), false);
    QCOMPARE(toggle.value(QStringLiteral("value")).toDouble(), 0.25);

    // A subtree, and one level of it.
    const QJsonObject page = run({ { QStringLiteral("cmd"), QStringLiteral("tree") },
                                   { QStringLiteral("root"), QStringLiteral("page") },
                                   { QStringLiteral("depth"), 0 } });
    QVERIFY(named(page.value(QStringLiteral("items")).toArray(), QStringLiteral("button"))
                    .isEmpty());
    QVERIFY(!named(page.value(QStringLiteral("items")).toArray(), QStringLiteral("topRow"))
                     .isEmpty());
}

void tst_Remote::theTreeByPrefixIsFlat()
{
    const QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("tree") },
                                     { QStringLiteral("prefix"), QStringLiteral("row-") } });
    const QJsonArray items = answer.value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 2);
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("objectName")).toString(),
             QStringLiteral("row-17"));
    QCOMPARE(items.at(1).toObject().value(QStringLiteral("text")).toString(),
             QStringLiteral("Row eighteen"));

    const QJsonObject one = run({ { QStringLiteral("cmd"), QStringLiteral("tree") },
                                  { QStringLiteral("name"), QStringLiteral("row-18") } });
    QCOMPARE(one.value(QStringLiteral("items")).toArray().size(), 1);
}

void tst_Remote::aTapIsAFingerAndAClickTheMouse()
{
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                               { QStringLiteral("target"), QStringLiteral("button") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("x")).toInt(), 80);
    QCOMPARE(answer.value(QStringLiteral("y")).toInt(), 30);
    QTRY_COMPARE(m_window->property("presses").toInt(), 1);
    QCOMPARE(m_window->property("lastPointer").toString(), QStringLiteral("finger"));

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("click") },
                   { QStringLiteral("target"), QStringLiteral("button") },
                   { QStringLiteral("x"), 5 },
                   { QStringLiteral("y"), 5 } });
    QCOMPARE(answer.value(QStringLiteral("x")).toInt(), 25);
    QTRY_COMPARE(m_window->property("presses").toInt(), 2);
    QCOMPARE(m_window->property("lastPointer").toString(), QStringLiteral("mouse"));
}

void tst_Remote::aPressNeedsAnItemThatCanBeReached()
{
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                               { QStringLiteral("target"), QStringLiteral("nobody") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), false);
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("NotFound"));

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"), QStringLiteral("off") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("TapFailed"));
    QCOMPARE(error(answer).value(QStringLiteral("message")).toString(),
             QStringLiteral("The item named off is not enabled."));

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("click") },
                   { QStringLiteral("target"), QStringLiteral("hiddenLabel") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("ClickFailed"));

    // Below the fold: there and visible, but under the window's edge.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"), QStringLiteral("toggle") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("TapFailed"));
    QVERIFY(error(answer)
                    .value(QStringLiteral("message"))
                    .toString()
                    .contains(QStringLiteral("scroll it into view")));
    QCOMPARE(m_window->property("presses").toInt(), 0);
}

void tst_Remote::aTargetByTextIsTheOneItemThatShowsIt()
{
    const QJsonObject byText{ { QStringLiteral("text"), QStringLiteral("Press") } };
    // The label lies in nothing else that shows this text: it is the one.
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                               { QStringLiteral("target"), byText } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QTRY_COMPARE(m_window->property("presses").toInt(), 1);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"),
                     QJsonObject{ { QStringLiteral("text"), QStringLiteral("Twice") } } } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("Ambiguous"));
    QCOMPARE(error(answer).value(QStringLiteral("matches")).toArray().size(), 2);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"),
                     QJsonObject{ { QStringLiteral("text"), QStringLiteral("Hidden") } } } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("NotFound"));
}

void tst_Remote::getReadsAPropertyOfAnItemOrTheWindow()
{
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("get") },
                               { QStringLiteral("target"), QStringLiteral("row-17") },
                               { QStringLiteral("property"), QStringLiteral("text") } });
    QCOMPARE(answer.value(QStringLiteral("value")).toString(), QStringLiteral("Row seventeen"));

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("get") },
                   { QStringLiteral("property"), QStringLiteral("presses") } });
    QCOMPARE(answer.value(QStringLiteral("value")).toInt(-1), 0);

    // What JSON has no word for goes as text.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("get") },
                   { QStringLiteral("target"), QStringLiteral("button") },
                   { QStringLiteral("property"), QStringLiteral("color") } });
    QCOMPARE(answer.value(QStringLiteral("value")).toString(), QStringLiteral("#2563eb"));

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("get") },
                   { QStringLiteral("target"), QStringLiteral("button") },
                   { QStringLiteral("property"), QStringLiteral("nothing") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("NoProperty"));
}

void tst_Remote::waitAnswersWhenItHoldsOrAfterItsTimeout()
{
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                               { QStringLiteral("target"), QStringLiteral("button") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("target"), QStringLiteral("hiddenLabel") },
                   { QStringLiteral("state"), QStringLiteral("exists") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("target"), QStringLiteral("hiddenLabel") },
                   { QStringLiteral("state"), QStringLiteral("gone") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("target"), QStringLiteral("hiddenLabel") },
                   { QStringLiteral("timeout"), 100 } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("Timeout"));
    QCOMPARE(error(answer).value(QStringLiteral("message")).toString(),
             QStringLiteral("Not reached within 100 ms: it is not visible."));

    // A value that comes later: the wait answers when it is there.
    QTimer::singleShot(150, m_window, [this] { m_window->setProperty("presses", 7); });
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("property"), QStringLiteral("presses") },
                   { QStringLiteral("value"), 7 } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QVERIFY(answer.value(QStringLiteral("waited")).toInt() >= 100);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("target"), QStringLiteral("toggle") },
                   { QStringLiteral("property"), QStringLiteral("checked") },
                   { QStringLiteral("value"), true },
                   { QStringLiteral("timeout"), 100 } });
    QCOMPARE(error(answer).value(QStringLiteral("message")).toString(),
             QStringLiteral("Not reached within 100 ms: checked is false."));
}

void tst_Remote::scrollBringsAnItemIntoView()
{
    const QJsonObject toggle{ { QStringLiteral("target"), QStringLiteral("toggle") } };
    // With room below it, so that the bar over the page's end is clear.
    QJsonObject request = toggle;
    request.insert(QStringLiteral("cmd"), QStringLiteral("scroll"));
    request.insert(QStringLiteral("margin"), 40);
    QJsonObject answer = run(request);
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("onScreen")).toBool(), true);
    QVERIFY(!answer.contains(QStringLiteral("covered")));
    // As little as needed: the item's bottom, and the margin, at the
    // page's bottom.
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 640.0);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"), QStringLiteral("toggle") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("hit")).toString(), QStringLiteral("toggle"));
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("wait") },
                   { QStringLiteral("target"), QStringLiteral("toggle") },
                   { QStringLiteral("property"), QStringLiteral("checked") },
                   { QStringLiteral("value"), true } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);

    // Back up: the item's top at the page's top.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("scroll") },
                   { QStringLiteral("target"), QStringLiteral("topRow") } });
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 10.0);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("scroll") },
                   { QStringLiteral("target"), QStringLiteral("button") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(),
             QStringLiteral("NoScrollArea"));
}

void tst_Remote::aPressOnACoveredItemIsRefused()
{
    // Into view without a margin: the item's bottom at the page's bottom,
    // which is where the bar lies over the page.
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("scroll") },
                               { QStringLiteral("target"), QStringLiteral("toggle") } });
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 600.0);
    QCOMPARE(answer.value(QStringLiteral("onScreen")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("covered")).toBool(), true);

    // The tree says so too, and not of an item nothing lies over.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tree") } });
    const QJsonArray items = answer.value(QStringLiteral("items")).toArray();
    QCOMPARE(named(items, QStringLiteral("toggle")).value(QStringLiteral("covered")).toBool(),
             true);
    QVERIFY(!named(items, QStringLiteral("button")).contains(QStringLiteral("covered")));
    QVERIFY(!named(items, QStringLiteral("bar")).contains(QStringLiteral("covered")));

    // The bar would take the press: refused, and nothing was pressed.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"), QStringLiteral("toggle") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(), QStringLiteral("Covered"));
    QVERIFY2(error(answer)
                     .value(QStringLiteral("message"))
                     .toString()
                     .contains(QStringLiteral("is covered there by the item named bar")),
             qPrintable(error(answer).value(QStringLiteral("message")).toString()));
    QTest::qWait(50);
    QCOMPARE(m_window->property("barPresses").toInt(), 0);
    QCOMPARE(m_window->findChild<QObject *>(QStringLiteral("toggle"))->property("checked").toBool(),
             false);

    // Asked for by name, the press goes where it goes.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"), QStringLiteral("toggle") },
                   { QStringLiteral("force"), true } });
    QCOMPARE(answer.value(QStringLiteral("hit")).toString(), QStringLiteral("bar"));
    QTRY_COMPARE(m_window->property("barPresses").toInt(), 1);

    // A label takes no press itself: tapped by its text, what lies around
    // it takes it, and that is no cover.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("tap") },
                   { QStringLiteral("target"),
                     QJsonObject{ { QStringLiteral("text"), QStringLiteral("Press") } } } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    QCOMPARE(answer.value(QStringLiteral("hit")).toString(), QStringLiteral("button"));
}

void tst_Remote::scrollMovesByAnAmountWithinBounds()
{
    QJsonObject answer = run(
            { { QStringLiteral("cmd"), QStringLiteral("scroll") }, { QStringLiteral("by"), 250 } });
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 250.0);

    // The end of the page: 1200 of content in 340 of view.
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("scroll") },
                   { QStringLiteral("target"), QStringLiteral("page") },
                   { QStringLiteral("by"), 5000 } });
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 860.0);

    answer = run({ { QStringLiteral("cmd"), QStringLiteral("scroll") },
                   { QStringLiteral("target"), QStringLiteral("row-17") },
                   { QStringLiteral("by"), -5000 } });
    QCOMPARE(answer.value(QStringLiteral("contentY")).toDouble(), 0.0);
}

void tst_Remote::aScreenshotIsThePngOfTheWindow()
{
    const QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("screenshot") } });
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    const QByteArray png =
            QByteArray::fromBase64(answer.value(QStringLiteral("data")).toString().toLatin1());
    const QImage image = QImage::fromData(png, "PNG");
    QVERIFY(!image.isNull());
    QCOMPARE(image.width(), answer.value(QStringLiteral("width")).toInt());
    const qreal ratio = answer.value(QStringLiteral("pixelRatio")).toDouble();
    QCOMPARE(qRound(image.width() / ratio), 320);
    // The button's blue, inside the button.
    QCOMPARE(image.pixelColor(qRound(30 * ratio), qRound(15 * ratio)),
             QColor(QStringLiteral("#2563eb")));
}

void tst_Remote::warningsAreTakenOnce()
{
    QuickUiTest::Remote::keepMessages();
    run({ { QStringLiteral("cmd"), QStringLiteral("warnings") } });
    QTest::ignoreMessage(QtWarningMsg, "the page said so");
    qWarning("the page said so");
    QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("warnings") } });
    const QJsonArray warnings = answer.value(QStringLiteral("warnings")).toArray();
    QCOMPARE(warnings.size(), 1);
    QCOMPARE(warnings.first().toObject().value(QStringLiteral("type")).toString(),
             QStringLiteral("warning"));
    QCOMPARE(warnings.first().toObject().value(QStringLiteral("message")).toString(),
             QStringLiteral("the page said so"));
    answer = run({ { QStringLiteral("cmd"), QStringLiteral("warnings") } });
    QCOMPARE(answer.value(QStringLiteral("warnings")).toArray().size(), 0);
}

void tst_Remote::anUnknownCommandIsRefused()
{
    const QJsonObject answer = run({ { QStringLiteral("cmd"), QStringLiteral("fly") } });
    QCOMPARE(error(answer).value(QStringLiteral("type")).toString(),
             QStringLiteral("UnknownCommand"));
}

void tst_Remote::theServerAnswersLineByLine()
{
    // Without the environment's word nothing listens.
    qunsetenv("QUICKUITEST_REMOTE");
    QVERIFY(!QuickUiTest::Remote::start());

    qputenv("QUICKUITEST_REMOTE", "1");
    qputenv("QUICKUITEST_REMOTE_PORT", "0");
    QuickUiTest::Remote::Server server;
    QVERIFY(server.listen(0));

    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, server.port());
    QVERIFY(socket.waitForConnected(5000));
    const auto readLine = [](QTcpSocket &from) {
        if (!QTest::qWaitFor([&from] { return from.canReadLine(); }, 5000))
            return QJsonObject();
        return QJsonDocument::fromJson(from.readLine()).object();
    };

    // Two commands in one write: answered in order, each with its id.
    socket.write("{\"id\":1,\"cmd\":\"tap\",\"target\":\"button\"}\n"
                 "{\"id\":\"second\",\"cmd\":\"get\",\"property\":\"presses\"}\n");
    QJsonObject answer = readLine(socket);
    QCOMPARE(answer.value(QStringLiteral("id")).toInt(), 1);
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
    answer = readLine(socket);
    QCOMPARE(answer.value(QStringLiteral("id")).toString(), QStringLiteral("second"));
    QCOMPARE(answer.value(QStringLiteral("value")).toInt(), 1);

    socket.write("not json\n");
    answer = readLine(socket);
    QCOMPARE(answer.value(QStringLiteral("error"))
                     .toObject()
                     .value(QStringLiteral("type"))
                     .toString(),
             QStringLiteral("BadRequest"));

    // A second controller is told so; the first one stays.
    QTcpSocket second;
    second.connectToHost(QHostAddress::LocalHost, server.port());
    QVERIFY(second.waitForConnected(5000));
    answer = readLine(second);
    QCOMPARE(answer.value(QStringLiteral("error"))
                     .toObject()
                     .value(QStringLiteral("type"))
                     .toString(),
             QStringLiteral("Busy"));

    // The controller goes, the app stays, and the next one is taken.
    socket.disconnectFromHost();
    QTRY_COMPARE(socket.state(), QAbstractSocket::UnconnectedState);
    QTest::qWait(50);
    QTcpSocket third;
    third.connectToHost(QHostAddress::LocalHost, server.port());
    QVERIFY(third.waitForConnected(5000));
    third.write("{\"cmd\":\"hello\"}\n");
    answer = readLine(third);
    QCOMPARE(answer.value(QStringLiteral("ok")).toBool(), true);
}

QTEST_MAIN(tst_Remote)
#include "tst_remote.moc"
