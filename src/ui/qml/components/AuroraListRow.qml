import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string title: ""
    property string subtitle: ""
    property url leadingIcon: ""
    property url trailingIcon: ""
    property string accessibleName: root.title
    property string accessibleDescription: root.subtitle
    property bool keyPressed: false

    signal activated

    implicitWidth: Theme.minTargetSize * 6
    implicitHeight: Math.max(Theme.minTargetSize, textCol.implicitHeight + Theme.spacingSm * 2)
    activeFocusOnTab: root.enabled
    focus: true
    opacity: root.enabled ? 1.0 : 0.6

    Accessible.role: Accessible.ListItem
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription
    Accessible.focusable: root.enabled

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraListRow: missing required accessibleName")
        }
    }

    Keys.onSpacePressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.activated()
    }
    Keys.onReturnPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.activated()
    }
    Keys.onEnterPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.activated()
    }
    Keys.onReleased: root.keyPressed = false

    Rectangle {
        id: bg

        anchors.fill: root
        border.color: root.activeFocus ? Theme.focusRing : "transparent"
        border.width: root.activeFocus ? 2 : 0
        color: !root.enabled
               ? Theme.surface
               : ((mouseArea.pressed || root.keyPressed)
                  ? Theme.surfaceVariant
                  : (mouseArea.containsMouse ? Theme.surfaceVariant : Theme.surface))
        radius: Theme.radiusSm

        RowLayout {
            anchors.fill: bg
            anchors.leftMargin: Theme.spacingMd
            anchors.rightMargin: Theme.spacingMd
            spacing: Theme.spacingMd

            AuroraIcon {
                color: root.enabled ? Theme.onSurface : Theme.disabled
                size: Theme.iconSizeMd
                source: root.leadingIcon
                visible: root.leadingIcon.toString() !== ""
            }

            ColumnLayout {
                id: textCol

                Layout.fillWidth: true
                spacing: 0

                Text {
                    Layout.fillWidth: true
                    color: root.enabled ? Theme.onSurface : Theme.disabled
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeMd
                    font.weight: Theme.fontWeightMedium
                    text: root.title
                }

                Text {
                    Layout.fillWidth: true
                    color: Theme.disabled
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSm
                    text: root.subtitle
                    visible: root.subtitle !== ""
                }
            }

            AuroraIcon {
                color: root.enabled ? Theme.onSurface : Theme.disabled
                size: Theme.iconSizeSm
                source: root.trailingIcon
                visible: root.trailingIcon.toString() !== ""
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
            root.activated()
        }
    }
}
