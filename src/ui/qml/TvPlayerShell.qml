pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

FocusScope {
    id: root

    property int currentIndex: 0
    property bool largeScreenMode: true
    property int overscanHorizontalPx: Math.round(root.width * 0.05)
    property int overscanVerticalPx: Math.round(root.height * 0.05)

    signal actionTriggered(string actionId)

    Accessible.name: qsTr("Large screen navigation shell")
    Accessible.role: Accessible.Pane

    Rectangle {
        anchors.fill: parent
        color: Theme.surface
    }

    ColumnLayout {
        anchors.bottomMargin: root.overscanVerticalPx
        anchors.fill: parent
        anchors.leftMargin: root.overscanHorizontalPx
        anchors.rightMargin: root.overscanHorizontalPx
        anchors.topMargin: root.overscanVerticalPx
        spacing: Theme.spacingLg

        Text {
            color: Theme.onSurface
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeXl
            font.weight: Theme.fontWeightBold
            text: qsTr("Aurora TV Mode")
        }

        RowLayout {
            id: actionRow

            focus: true
            spacing: Theme.spacingMd

            AuroraButton {
                id: playBtn

                KeyNavigation.right: libraryBtn
                accessibleName: qsTr("Resume Playback")
                focus: root.currentIndex === 0
                primary: true
                text: qsTr("Play")

                onClicked: root.actionTriggered("playback.play_pause")
            }

            AuroraButton {
                id: libraryBtn

                KeyNavigation.left: playBtn
                KeyNavigation.right: settingsBtn
                accessibleName: qsTr("Browse Library")
                focus: root.currentIndex === 1
                text: qsTr("Library")

                onClicked: root.actionTriggered("nav.library")
            }

            AuroraButton {
                id: settingsBtn

                KeyNavigation.left: libraryBtn
                accessibleName: qsTr("Open Settings")
                focus: root.currentIndex === 2
                text: qsTr("Settings")

                onClicked: root.actionTriggered("nav.settings")
            }
        }
    }
}
