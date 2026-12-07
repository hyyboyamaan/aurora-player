import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property string tone: "info" // "info" | "danger"
    property bool dismissible: true
    property string accessibleName: root.text
    property string accessibleDescription: ""

    signal dismissed

    implicitWidth: Theme.minTargetSize * 6
    implicitHeight: Math.max(Theme.minTargetSize, row.implicitHeight + Theme.spacingSm * 2)
    visible: root.text !== ""

    Accessible.role: Accessible.AlertMessage
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraBanner: missing required accessibleName")
        }
    }

    Rectangle {
        id: bg

        anchors.fill: root
        color: root.tone === "danger" ? Theme.danger : Theme.surfaceVariant
        radius: Theme.radiusSm

        RowLayout {
            id: row

            anchors.fill: bg
            anchors.leftMargin: Theme.spacingMd
            anchors.rightMargin: Theme.spacingMd
            spacing: Theme.spacingSm

            AuroraIcon {
                color: root.tone === "danger" ? Theme.onDanger : Theme.accent
                size: Theme.iconSizeMd
                source: root.tone === "danger"
                        ? "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/warning.svg"
                        : "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/info.svg"
            }

            Text {
                Layout.fillWidth: true
                color: root.tone === "danger" ? Theme.onDanger : Theme.onSurface
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSm
                font.weight: Theme.fontWeightMedium
                text: root.text
            }

            AuroraIconButton {
                accessibleName: qsTr("Dismiss banner")
                iconSize: Theme.iconSizeSm
                iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/close.svg"
                visible: root.dismissible

                onClicked: root.dismissed()
            }
        }
    }
}
