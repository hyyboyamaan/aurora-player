pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property bool alwaysOnTop: false
    property bool miniPlayerActive: false

    signal exitMiniPlayerRequested
    signal toggleAlwaysOnTopRequested

    Accessible.name: qsTr("Mini-Player Controls")
    Accessible.role: Accessible.ToolBar
    visible: root.miniPlayerActive

    Rectangle {
        anchors.fill: parent
        color: Theme.surfaceVariant
        radius: Theme.radiusSm
        border.color: Theme.focusRing
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: Theme.spacingSm
            spacing: Theme.spacingSm

            AuroraButton {
                accessibleName: qsTr("Toggle always on top")
                text: root.alwaysOnTop ? qsTr("Pinned") : qsTr("Pin")
                onClicked: root.toggleAlwaysOnTopRequested()
            }

            Item {
                Layout.fillWidth: true
            }

            AuroraButton {
                accessibleName: qsTr("Restore normal window")
                primary: true
                text: qsTr("Expand")
                onClicked: root.exitMiniPlayerRequested()
            }
        }
    }
}
