pragma ComponentBehavior: Bound
import QtQuick
import Aurora.Ui 1.0

Item {
    id: root

    property string variant: "seek" // "seek" | "volume"
    property real from: 0.0
    property real to: 1.0
    property real value: 0.0
    property real stepSize: root.variant === "volume" ? 0.05 : 5000.0
    property real bufferedProgress: 0.0
    property var chapterMarkers: []
    property string hoverPreviewText: ""
    property real hoverRatio: 0.0
    property string accessibleName: ""
    property string accessibleDescription: ""
    property bool pressed: mouseArea.pressed
    readonly property bool hovered: mouseArea.containsMouse

    signal moved(real newValue)
    signal beginScrub(real ratio01)
    signal scrubMoved(real ratio01)
    signal endScrub(real ratio01)
    signal hoverPositionChanged(real ratio01)

    function clamped(v: real): real {
        if (root.to <= root.from) {
            return root.from
        }
        return Math.max(root.from, Math.min(root.to, v))
    }

    function ratio(): real {
        if (root.to <= root.from) {
            return 0.0
        }
        return (root.clamped(root.value) - root.from) / (root.to - root.from)
    }

    function ratioFromX(xPos: real): real {
        var usable = Math.max(1, track.width)
        var raw = Math.max(0.0, Math.min(1.0, (xPos - track.x) / usable))
        return root.LayoutMirroring.enabled ? (1.0 - raw) : raw
    }

    function setFromX(xPos: real) {
        var r = root.ratioFromX(xPos)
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
        var delta = root.LayoutMirroring.enabled ? root.stepSize : -root.stepSize
        var next = root.clamped(root.value + delta)
        root.value = next
        root.moved(next)
        event.accepted = true
    }
    Keys.onRightPressed: function(event) {
        if (!root.enabled) {
            return
        }
        var delta = root.LayoutMirroring.enabled ? -root.stepSize : root.stepSize
        var next = root.clamped(root.value + delta)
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
                id: bufferedBar

                anchors.bottom: track.bottom
                anchors.top: track.top
                color: Theme.onSurface
                opacity: 0.35
                radius: Theme.radiusPill
                visible: root.variant === "seek" && root.bufferedProgress > 0.0
                width: Math.round(track.width * Math.max(0.0, Math.min(1.0, root.bufferedProgress)))
                x: root.LayoutMirroring.enabled ? (track.width - width) : 0
            }

            Rectangle {
                id: fillBar

                anchors.bottom: track.bottom
                anchors.top: track.top
                color: root.enabled ? Theme.accent : Theme.disabled
                radius: Theme.radiusPill
                width: Math.round(track.width * root.ratio())
                x: root.LayoutMirroring.enabled ? (track.width - width) : 0
            }

            Repeater {
                model: root.variant === "seek" ? root.chapterMarkers : []

                delegate: Rectangle {
                    id: chapterTick

                    required property var modelData
                    readonly property real markerRatio: root.to > root.from
                                                        ? Math.max(0.0, Math.min(1.0, (Number(chapterTick.modelData) - root.from) / (root.to - root.from)))
                                                        : 0.0
                    readonly property real visualRatio: root.LayoutMirroring.enabled
                                                        ? (1.0 - chapterTick.markerRatio)
                                                        : chapterTick.markerRatio

                    anchors.verticalCenter: track.verticalCenter
                    color: Theme.surface
                    height: track.height
                    opacity: 0.85
                    width: 2
                    x: Math.max(0, Math.min(track.width - width, Math.round(track.width * chapterTick.visualRatio - width / 2)))
                    z: 1
                }
            }

            Rectangle {
                id: handle

                readonly property real visualRatio: root.LayoutMirroring.enabled
                                                    ? (1.0 - root.ratio())
                                                    : root.ratio()

                anchors.verticalCenter: track.verticalCenter
                border.color: root.activeFocus ? Theme.focusRing : Theme.surface
                border.width: root.activeFocus ? 2 : 1
                color: root.enabled ? Theme.onSurface : Theme.disabled
                height: (mouseArea.containsMouse || mouseArea.pressed || root.activeFocus)
                        ? Theme.iconSizeMd
                        : Theme.iconSizeSm
                radius: Theme.radiusPill
                width: height
                x: Math.max(0, Math.min(track.width - width, Math.round(track.width * handle.visualRatio - width / 2)))
                z: 2
            }
        }
    }

    AuroraTooltip {
        id: hoverTooltip

        readonly property real visualHoverRatio: root.LayoutMirroring.enabled
                                                 ? (1.0 - root.hoverRatio)
                                                 : root.hoverRatio

        accessibleName: hoverTooltip.text !== "" ? hoverTooltip.text : qsTr("Seek time preview")
        shown: root.variant === "seek"
               && root.hoverPreviewText !== ""
               && (mouseArea.containsMouse || mouseArea.pressed)
        text: root.hoverPreviewText
        x: Math.max(0, Math.min(root.width - width, Math.round(track.x + hoverTooltip.visualHoverRatio * track.width - width / 2)))
        y: -height - Theme.spacingXs
        z: 100
    }

    MouseArea {
        id: mouseArea

        anchors.fill: root
        enabled: root.enabled
        hoverEnabled: true

        onPositionChanged: function(mouse) {
            var r = root.ratioFromX(mouse.x)
            root.hoverRatio = r
            root.hoverPositionChanged(r)
            if (mouseArea.pressed) {
                root.setFromX(mouse.x)
                root.scrubMoved(r)
            }
        }
        onPressed: function(mouse) {
            root.forceActiveFocus()
            var r = root.ratioFromX(mouse.x)
            root.hoverRatio = r
            root.hoverPositionChanged(r)
            root.beginScrub(r)
            root.setFromX(mouse.x)
        }
        onReleased: function(mouse) {
            var r = root.ratioFromX(mouse.x)
            root.endScrub(r)
        }
    }
}
