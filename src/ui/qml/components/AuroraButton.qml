import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property url iconSource: ""
    property string accessibleName: root.text
    property string accessibleDescription: ""
    property bool primary: false
    property bool keyPressed: false
    property bool keyboardFocus: false
    property bool pointerPressed: false
    property string tooltipText: ""

    signal clicked

    implicitWidth: Math.max(Theme.minTargetSize, contentRow.implicitWidth + Theme.spacingLg * 2)
    implicitHeight: Theme.minTargetSize
    activeFocusOnTab: root.enabled
    focus: true
    opacity: root.enabled ? 1.0 : 0.6

    onActiveFocusChanged: {
        if (root.activeFocus && !root.pointerPressed) {
            root.keyboardFocus = true
        } else if (!root.activeFocus) {
            root.keyboardFocus = false
            root.pointerPressed = false
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription
    Accessible.focusable: root.enabled

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraButton: missing required accessibleName")
        }
    }

    Keys.onSpacePressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.clicked()
    }
    Keys.onReturnPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.clicked()
    }
    Keys.onEnterPressed: function(event) {
        if (!root.enabled) {
            return
        }
        root.keyPressed = true
        event.accepted = true
        root.clicked()
    }
    Keys.onReleased: root.keyPressed = false

    Rectangle {
        id: background

        anchors.fill: root
        border.color: (root.activeFocus && root.keyboardFocus) ? Theme.focusRing : Theme.surfaceVariant
        border.width: (root.activeFocus && root.keyboardFocus) ? 2 : 1
        color: !root.enabled
               ? Theme.surfaceVariant
               : ((mouseArea.pressed || root.keyPressed)
                  ? (root.primary ? Theme.accent : Theme.surface)
                  : (mouseArea.containsMouse
                     ? (root.primary ? Theme.accent : Theme.surfaceVariant)
                     : (root.primary ? Theme.accent : Theme.surfaceVariant)))
        radius: Theme.radiusMd

        RowLayout {
            id: contentRow

            anchors.centerIn: background
            spacing: Theme.spacingSm

            AuroraIcon {
                color: !root.enabled
                       ? Theme.disabled
                       : (root.primary ? Theme.onAccent : Theme.onSurface)
                size: Theme.iconSizeSm
                source: root.iconSource
                visible: root.iconSource.toString() !== ""
            }

            Text {
                color: !root.enabled
                       ? Theme.disabled
                       : (root.primary ? Theme.onAccent : Theme.onSurface)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeMd
                font.weight: Theme.fontWeightMedium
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

        onPressed: {
            root.pointerPressed = true
            root.keyboardFocus = false
        }
        onReleased: root.pointerPressed = false
        onClicked: {
            root.clicked()
        }
    }

    AuroraTooltip {
        id: tooltip

        accessibleName: tooltip.text !== "" ? tooltip.text : root.accessibleName
        anchors.bottom: root.top
        anchors.bottomMargin: Theme.spacingXs
        anchors.horizontalCenter: root.horizontalCenter
        shown: root.tooltipText !== "" && (mouseArea.containsMouse || root.activeFocus)
        text: root.tooltipText
        z: 100
    }
}
