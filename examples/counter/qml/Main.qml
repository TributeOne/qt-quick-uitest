// Copyright (c) 2026 qt-quick-uitest contributors
// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound
import QtQuick

// The example app's window: a count, a button that adds one and a button
// that sets it back. Every item a scenario looks for has an objectName.
Window {
    id: window

    property int count: 0

    component CounterButton: Rectangle {
        id: button

        property alias text: label.text

        signal clicked

        width: 200
        height: 48
        radius: 8
        color: area.pressed ? "#1d4ed8" : "#2563eb"

        Text {
            id: label

            anchors.centerIn: parent
            color: "#ffffff"
            font.pixelSize: 18
        }

        MouseArea {
            id: area

            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    width: 360
    height: 480
    visible: true
    title: "Counter"
    color: "#ffffff"

    Column {
        anchors.centerIn: parent
        spacing: 24

        Text {
            objectName: "countLabel"
            anchors.horizontalCenter: parent.horizontalCenter
            text: window.count.toString()
            color: "#111827"
            font.pixelSize: 72
        }

        CounterButton {
            objectName: "incrementButton"
            text: "Add one"
            onClicked: window.count += 1
        }

        CounterButton {
            objectName: "resetButton"
            text: "Reset"
            onClicked: window.count = 0
        }
    }
}
