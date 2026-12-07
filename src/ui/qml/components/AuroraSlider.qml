import QtQuick
import Aurora.Ui 1.0

Item {
    id: root

    property string variant: "seek" // "seek" | "volume"
    property real from: 0.0
    property real to: 1.0
    property real value: 0.0
    property real stepSize: root.variant === "volume" ? 0.05 : 5000.0
    property string accessibleName: ""
    property string accessibleDescription: ""
    property bool pressed: mouseArea.pressed

    signal moved(real newValue)

    function clamped(v) {
        if (root.to <= root.from) {
            return root.from
        }
        return Math.max(root.from, Math.min(root.to, v))
    }

    function ratio() {
        if (root.to <= root.from) {
            return 0.0
        }
        return (root.clamped(root.value) - root.from) / (root.to - root.from)
    }

    function setFromX(xPos) {
        var usable = Math.max(1, track.width)
        var r = Math.max(0.0, Math.min(1.0, (xPos - track.x) / usable))
        var next = root.clamped(root.from + r * (root.to - root.from))
        root.value = next
        root.moved(next)
    }

    implicitWidth: root.variant === "volume" ? Theme.minTargetSize * 3 : Theme.minTargetSize * 5
    implicitHeight: Theme.minTargetSize
    activeFocusOnTab: root.enabled
    focus: true
    opacity: root.enabled ? 1.0 : 0.6

    Accessible.role: Accessible.Slider
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription
    Accessible.focusable: root.enabled

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraSlider: missing required accessibleName")
        }
    }

    Keys.onLeftPressed: function(event) {
        if (!root.enabled) {
            return
        }
        var next = root.clamped(root.value - root.stepSize)
        root.value = next
        root.moved(next)
        event.accepted = true
    }
    Keys.onRightPressed: function(event) {
        if (!root.enabled) {
            return
        }
        var next = root.clamped(root.value + root.stepSize)
        root.value = next
        root.moved(next)
        event.accepted = true
    }

    Rectangle {
        id: focusFrame

        anchors.fill: root
        border.color: root.activeFocus ? Theme.focusRing : "transparent"
        border.width: root.activeFocus ? 2 : 0
        color: "transparent"
        radius: Theme.radiusMd

        Rectangle {
            id: track

            anchors.left: focusFrame.left
            anchors.leftMargin: Theme.spacingMd
            anchors.right: focusFrame.right
            anchors.rightMargin: Theme.spacingMd
            anchors.verticalCenter: focusFrame.verticalCenter
            color: Theme.surfaceVariant
            height: root.variant === "seek" ? Theme.spacingSm : Theme.spacingXs
            radius: Theme.radiusPill

            Rectangle {
                id: fillBar

                anchors.bottom: track.bottom
                anchors.left: track.left
                anchors.top: track.top
                color: root.enabled ? Theme.accent : Theme.disabled
                radius: Theme.radiusPill
                width: Math.round(track.width * root.ratio())
            }

            Rectangle {
                id: handle

                anchors.verticalCenter: track.verticalCenter
                border.color: root.activeFocus ? Theme.focusRing : Theme.surface
                border.width: root.activeFocus ? 2 : 1
                color: root.enabled ? Theme.onSurface : Theme.disabled
                height: (mouseArea.containsMouse || mouseArea.pressed || root.activeFocus)
                        ? Theme.iconSizeMd
                        : Theme.iconSizeSm
                radius: Theme.radiusPill
                width: height
                x: Math.max(0, Math.min(track.width - width, Math.round(track.width * root.ratio() - width / 2)))
            }
        }
    }

    MouseArea {
        id: mouseArea

        anchors.fill: root
        enabled: root.enabled
        hoverEnabled: true

        onPositionChanged: function(mouse) {
            if (mouseArea.pressed) {
                root.setFromX(mouse.x)
            }
        }
        onPressed: function(mouse) {
            root.forceActiveFocus()
            root.setFromX(mouse.x)
        }
    }
}
