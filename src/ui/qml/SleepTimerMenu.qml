pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string countdownText: ""
    property bool timerActive: false

    signal cancelTimerRequested
    signal start15MinRequested
    signal startEndOfItemRequested

    Accessible.name: qsTr("Sleep Timer")
    Accessible.role: Accessible.Pane

    RowLayout {
        anchors.fill: parent
        spacing: Theme.spacingSm

        AuroraButton {
            accessibleName: qsTr("Sleep timer 15 minutes")
            text: qsTr("15 min")
            onClicked: root.start15MinRequested()
        }

        AuroraButton {
            accessibleName: qsTr("Sleep at end of track")
            text: qsTr("End of Track")
            onClicked: root.startEndOfItemRequested()
        }

        AuroraButton {
            accessibleName: qsTr("Cancel sleep timer")
            enabled: root.timerActive
            text: root.timerActive ? root.countdownText : qsTr("Off")
            onClicked: root.cancelTimerRequested()
        }
    }
}
