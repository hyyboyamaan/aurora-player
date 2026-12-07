import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property bool checked: false
    property string text: ""
    property string accessibleName: root.text
    property string accessibleDescription: ""

    signal toggled(bool checked)

    function activate() {
        if (!root.enabled) {
            return
        }
        root.checked = !root.checked
        root.toggled(root.checked)
    }

    implicitWidth: Math.max(Theme.minTargetSize, row.implicitWidth + Theme.spacingMd * 2)
    implicitHeight: Theme.minTargetSize
    activeFocusOnTab: root.enabled
    focus: true
    opacity: root.enabled ? 1.0 : 0.6

    Accessible.role: Accessible.CheckBox
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription
    Accessible.checked: root.checked
    Accessible.focusable: root.enabled

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraToggle: missing required accessibleName")
        }
    }

    Keys.onSpacePressed: function(event) {
        root.activate()
        event.accepted = true
    }
    Keys.onReturnPressed: function(event) {
        root.activate()
        event.accepted = true
    }
    Keys.onEnterPressed: function(event) {
        root.activate()
        event.accepted = true
    }

    Rectangle {
        id: focusBox

        anchors.fill: root
        border.color: root.activeFocus ? Theme.focusRing : "transparent"
        border.width: root.activeFocus ? 2 : 0
        color: mouseArea.containsMouse && root.enabled ? Theme.surfaceVariant : "transparent"
        radius: Theme.radiusMd

        RowLayout {
            id: row

            anchors.centerIn: focusBox
            spacing: Theme.spacingSm

            Rectangle {
                id: pill

                color: !root.enabled
                       ? Theme.disabled
                       : (root.checked ? Theme.accent : Theme.surfaceVariant)
                implicitHeight: Theme.iconSizeMd + Theme.spacingXs
                implicitWidth: Theme.minTargetSize
                radius: Theme.radiusPill

                Rectangle {
                    id: knob

                    anchors.verticalCenter: pill.verticalCenter
                    color: root.checked ? Theme.onAccent : Theme.onSurface
                    height: Theme.iconSizeSm
                    radius: Theme.radiusPill
                    width: Theme.iconSizeSm
                    x: root.checked ? (pill.width - width - Theme.spacingXs) : Theme.spacingXs
                }
            }

            Text {
                color: root.enabled ? Theme.onSurface : Theme.disabled
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                text: root.text
                visible: root.text !== ""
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
            root.activate()
        }
    }
}
