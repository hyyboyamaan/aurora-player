pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string nextTitle: ""
    property bool overlayVisible: false
    property int secondsRemaining: 5

    signal cancelRequested
    signal playNextRequested

    Accessible.name: qsTr("Next Episode Autoplay")
    Accessible.role: Accessible.Pane
    visible: root.overlayVisible

    Rectangle {
        anchors.fill: parent
        color: Theme.surfaceVariant
        radius: Theme.radiusMd
        border.color: Theme.focusRing
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: Theme.spacingMd
            spacing: Theme.spacingMd

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                text: qsTr("Up Next: ") + root.nextTitle
                elide: Text.ElideRight
            }

            AuroraButton {
                accessibleName: qsTr("Cancel autoplay")
                text: qsTr("Cancel")
                onClicked: root.cancelRequested()
            }

            AuroraButton {
                accessibleName: qsTr("Play next episode now")
                primary: true
                text: qsTr("Play Next")
                onClicked: root.playNextRequested()
            }
        }
    }
}
