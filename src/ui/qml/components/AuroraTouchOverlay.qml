pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property bool firstRunHintVisible: false
    property bool helpSheetVisible: false
    property string hudText: ""
    property bool hudVisible: false

    signal helpDismissed
    signal hintDismissed
    signal nonGestureSkipBack
    signal nonGestureSkipForward
    signal nonGestureToggleControls

    Accessible.name: qsTr("Playback touch and accessibility controls")
    Accessible.role: Accessible.Pane

    Rectangle {
        id: hudPill

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Theme.spacingLg
        color: Theme.surfaceVariant
        implicitHeight: hudLabel.implicitHeight + Theme.spacingSm * 2
        implicitWidth: hudLabel.implicitWidth + Theme.spacingLg * 2
        radius: Theme.radiusPill
        visible: root.hudVisible && root.hudText !== ""

        Text {
            id: hudLabel

            anchors.centerIn: parent
            color: Theme.onSurface
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeMd
            text: root.hudText
        }
    }
    RowLayout {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.margins: Theme.spacingMd
        spacing: Theme.spacingSm
        visible: root.firstRunHintVisible

        Text {
            color: Theme.onSurface
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSm
            text: qsTr("Swipe to seek, adjust volume or brightness. Double-tap sides to skip.")
        }
        AuroraButton {
            accessibleName: qsTr("Dismiss gesture hint")
            text: qsTr("Got it")

            onClicked: root.hintDismissed()
        }
    }
    AuroraDialog {
        anchors.centerIn: parent
        cancelText: qsTr("Skip Forward")
        confirmText: qsTr("Close")
        message: qsTr("Horizontal drag: Seek | Right edge: Volume | Left edge: Brightness | Long-press: 2x Speed")
        open: root.helpSheetVisible
        title: qsTr("Touch Gestures")

        onAccepted: root.helpDismissed()
        onRejected: root.nonGestureSkipForward()
    }
    RowLayout {
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: Theme.spacingMd
        spacing: Theme.spacingSm
        visible: root.helpSheetVisible

        AuroraButton {
            accessibleName: qsTr("Skip backward")
            text: qsTr("Skip Back")

            onClicked: root.nonGestureSkipBack()
        }
        AuroraButton {
            accessibleName: qsTr("Toggle controls")
            text: qsTr("Controls")

            onClicked: root.nonGestureToggleControls()
        }
        AuroraButton {
            accessibleName: qsTr("Skip forward")
            text: qsTr("Skip Forward")

            onClicked: root.nonGestureSkipForward()
        }
    }
}
