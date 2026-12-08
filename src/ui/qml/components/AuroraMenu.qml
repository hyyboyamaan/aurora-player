import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    default property alias contentData: itemsColumn.data
    property bool open: false
    property string accessibleName: ""
    property string accessibleDescription: ""

    signal closed

    function showMenu() {
        root.open = true
        for (const child of itemsColumn.children) {
            if (child.enabled && child.visible) {
                child.forceActiveFocus()
                break
            }
        }
    }

    function closeMenu() {
        if (root.open) {
            root.open = false
            root.closed()
        }
    }

    function moveFocus(delta: int) {
        var focusables = []
        var cur = -1
        for (const child of itemsColumn.children) {
            if (child.enabled && child.visible) {
                if (child.activeFocus) {
                    cur = focusables.length
                }
                focusables.push(child)
            }
        }
        if (focusables.length === 0) {
            return
        }
        var next = cur < 0 ? 0 : (cur + delta + focusables.length) % focusables.length
        focusables[next].forceActiveFocus()
    }

    implicitWidth: Math.max(Theme.minTargetSize * 4, itemsColumn.implicitWidth + Theme.spacingSm * 2)
    implicitHeight: root.open ? itemsColumn.implicitHeight + Theme.spacingSm * 2 : 0
    visible: root.open

    Accessible.role: Accessible.PopupMenu
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraMenu: missing required accessibleName")
        }
    }

    Keys.onEscapePressed: function(event) {
        if (root.open) {
            root.closeMenu()
            event.accepted = true
        }
    }
    Keys.onUpPressed: function(event) {
        root.moveFocus(-1)
        event.accepted = true
    }
    Keys.onDownPressed: function(event) {
        root.moveFocus(1)
        event.accepted = true
    }

    Rectangle {
        anchors.fill: root
        border.color: Theme.focusRing
        border.width: 1
        color: Theme.surfaceVariant
        radius: Theme.radiusMd

        ColumnLayout {
            id: itemsColumn

            anchors.fill: parent
            anchors.margins: Theme.spacingSm
            spacing: Theme.spacingXs
        }
    }
}
