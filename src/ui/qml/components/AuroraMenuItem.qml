import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property url iconSource: ""
    property string accessibleName: root.text
    property string accessibleDescription: ""
    property bool keyPressed: false

    signal triggered

    implicitWidth: Theme.minTargetSize * 4
    implicitHeight: Theme.minTargetSize
    activeFocusOnTab: root.enabled
    focus: true
    opacity: root.enabled ? 1.0 : 0.6

    Accessible.role: Accessible.MenuItem
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription
    Accessible.focusable: root.enabled

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraMenuItem: missing required accessibleName")
        }
    }

    Keys.onSpacePressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.triggered()
    }
    Keys.onReturnPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.triggered()
    }
    Keys.onEnterPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.triggered()
    }
    Keys.onReleased: root.keyPressed = false

    Rectangle {
        id: bg

        anchors.fill: root
        border.color: root.activeFocus ? Theme.focusRing : "transparent"
        border.width: root.activeFocus ? 2 : 0
        color: !root.enabled
               ? Theme.surfaceVariant
               : ((mouseArea.pressed || root.keyPressed || mouseArea.containsMouse || root.activeFocus)
                  ? Theme.surface
                  : Theme.surfaceVariant)
        radius: Theme.radiusSm

        RowLayout {
            anchors.fill: bg
            anchors.leftMargin: Theme.spacingMd
            anchors.rightMargin: Theme.spacingMd
            spacing: Theme.spacingSm

            AuroraIcon {
                color: root.enabled ? Theme.onSurface : Theme.disabled
                size: Theme.iconSizeSm
                source: root.iconSource
                visible: root.iconSource.toString() !== ""
            }

            Text {
                Layout.fillWidth: true
                color: root.enabled ? Theme.onSurface : Theme.disabled
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                text: root.text
            }
        }
    }

    MouseArea {
        id: mouseArea

        anchors.fill: root
        enabled: root.enabled
        hoverEnabled: true

        onClicked: {
            root.forceActiveFocus()
            root.triggered()
        }
    }
}
