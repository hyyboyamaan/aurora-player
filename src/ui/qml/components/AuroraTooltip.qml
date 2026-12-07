import QtQuick
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property bool shown: false
    property string accessibleName: root.text
    property string accessibleDescription: ""

    implicitWidth: label.implicitWidth + Theme.spacingMd * 2
    implicitHeight: label.implicitHeight + Theme.spacingSm * 2
    visible: root.shown && root.text !== ""

    Accessible.role: Accessible.ToolTip
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraTooltip: missing required accessibleName")
        }
    }

    Rectangle {
        anchors.fill: root
        border.color: Theme.focusRing
        border.width: 1
        color: Theme.surfaceVariant
        radius: Theme.radiusSm

        Text {
            id: label

            anchors.centerIn: parent
            color: Theme.onSurface
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeXs
            text: root.text
        }
    }
}
