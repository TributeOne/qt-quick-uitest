// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound
import QtQuick

// The "app" of tst_remote: a button that counts taps, a switch-like item,
// two items of one text, a page that scrolls with a row below the fold, and
// a bar over the page's lower end.
Window {
    id: window

    property int presses: 0
    property string lastPointer: ""
    property int barPresses: 0

    width: 320
    height: 400
    visible: true
    title: "Remote page"

    Rectangle {
        objectName: "button"
        x: 20
        y: 10
        width: 120
        height: 40
        color: "#2563eb"
        Accessible.name: "Count a press"
        Accessible.role: Accessible.Button

        Text {
            anchors.centerIn: parent
            text: "Press"
        }

        TapHandler {
            onTapped: (point, button) => {
                window.presses += 1;
                window.lastPointer = point.device.type === PointerDevice.TouchScreen ? "finger" : "mouse";
            }
        }
    }

    Rectangle {
        objectName: "off"
        x: 160
        y: 10
        width: 60
        height: 40
        enabled: false
    }

    Text {
        x: 240
        y: 10
        text: "Twice"
    }

    Text {
        x: 240
        y: 30
        text: "Twice"
    }

    Item {
        objectName: "hiddenPage"
        visible: false

        Text {
            objectName: "hiddenLabel"
            text: "Hidden"
        }
    }

    Flickable {
        id: page

        objectName: "page"
        x: 0
        y: 60
        width: 320
        height: 340
        clip: true
        contentHeight: 1200

        Text {
            objectName: "topRow"
            y: 10
            text: "Top"
        }

        Rectangle {
            id: toggle

            property bool checked: false
            property real value: 0.25

            objectName: "toggle"
            x: 20
            y: 900
            width: 80
            height: 40
            color: checked ? "#16a34a" : "#9ca3af"

            TapHandler {
                onTapped: toggle.checked = !toggle.checked
            }
        }

        Text {
            objectName: "row-17"
            y: 1000
            text: "Row seventeen"
        }

        Text {
            objectName: "row-18"
            y: 1040
            text: "Row eighteen"
        }
    }

    // A bar over the lower end of the page, as an app lays one over a list:
    // what the page scrolls to its end lies under it.
    Rectangle {
        objectName: "bar"
        x: 0
        y: 360
        width: 320
        height: 40
        color: "#111827"

        TapHandler {
            onTapped: window.barPresses += 1
        }
    }
}
