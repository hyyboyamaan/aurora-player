import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property bool open: false
    property int durationMs: 3000
    property string accessibleName: root.text
    property string accessibleDescription: ""

    signal dismissed

    function show(message) {
        if (message !== undefined) {
            root.text = message
        }
        root.open = true
        if (root.durationMs > 0) {
            autoHideTimer.restart()
        }
    }

    function hide() {
        autoHideTimer.stop()
        if (root.open) {
            root.open = false
            root.dismissed()
        }
    }

    implicitWidth: Math.max(Theme.minTargetSize * 5, row.implicitWidth + Theme.spacingLg * 2)
    implicitHeight: Math.max(Theme.minTargetSize, row.implicitHeight + Theme.spacingSm * 2)
    visible: root.open && root.text !== ""

    Accessible.role: Accessible.Notification
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraToast: missing required accessibleName")
        }
    }

    Timer {
        id: autoHideTimer

        interval: root.durationMs
        repeat: false

        onTriggered: root.hide()
    }

    Rectangle {
        anchors.fill: root
        border.color: Theme.focusRing
        border.width: 1
        color: Theme.surfaceVariant
        radius: Theme.radiusMd

        RowLayout {
            id: row

            anchors.fill: parent
            anchors.leftMargin: Theme.spacingMd
            anchors.rightMargin: Theme.spacingMd
            spacing: Theme.spacingSm

            AuroraIcon {
                color: Theme.accent
                size: Theme.iconSizeSm
                source: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/check.svg"
            }

            Text {
                Layout.fillWidth: true
                color: Theme.onSurface
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                text: root.text
            }

            AuroraIconButton {
                accessibleName: qsTr("Close notification")
                iconSize: Theme.iconSizeSm
                iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/close.svg"

                onClicked: root.hide()
            }
        }
    }
}
