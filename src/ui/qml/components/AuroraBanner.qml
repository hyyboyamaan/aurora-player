import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string text: ""
    property string tone: "info" // "info" | "danger"
    property bool dismissible: true
    property string actionLabel: ""
    property string detailsText: ""
    property bool detailsExpanded: false
    property string accessibleName: root.text
    property string accessibleDescription: ""

    signal dismissed
    signal actionTriggered
    signal copyDetailsRequested

    implicitWidth: Theme.minTargetSize * 6
    implicitHeight: Math.max(Theme.minTargetSize, bannerColumn.implicitHeight + Theme.spacingSm * 2)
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

        ColumnLayout {
            id: bannerColumn

            anchors.fill: bg
            anchors.leftMargin: Theme.spacingMd
            anchors.rightMargin: Theme.spacingMd
            spacing: Theme.spacingXs

            RowLayout {
                id: row

                Layout.fillWidth: true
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

                AuroraButton {
                    accessibleName: root.actionLabel !== "" ? root.actionLabel : qsTr("Recover")
                    objectName: "bannerActionButton"
                    text: root.actionLabel
                    visible: root.actionLabel !== ""

                    onClicked: root.actionTriggered()
                }

                AuroraButton {
                    accessibleName: root.detailsExpanded ? qsTr("Hide details") : qsTr("Show details")
                    objectName: "bannerDetailsToggle"
                    text: root.detailsExpanded ? qsTr("Hide Details") : qsTr("Details")
                    visible: root.detailsText !== ""

                    onClicked: root.detailsExpanded = !root.detailsExpanded
                }

                AuroraIconButton {
                    accessibleName: qsTr("Dismiss banner")
                    iconSize: Theme.iconSizeSm
                    iconSource: "qrc:/qt/qml/Aurora/Ui/src/ui/qml/assets/icons/close.svg"
                    visible: root.dismissible

                    onClicked: root.dismissed()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacingSm
                visible: root.detailsExpanded && root.detailsText !== ""

                Text {
                    Layout.fillWidth: true
                    color: root.tone === "danger" ? Theme.onDanger : Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeXs
                    objectName: "bannerDetailsText"
                    text: root.detailsText
                    wrapMode: Text.Wrap
                }

                AuroraButton {
                    accessibleName: qsTr("Copy error details")
                    objectName: "bannerCopyDetailsButton"
                    text: qsTr("Copy")

                    onClicked: root.copyDetailsRequested()
                }
            }
        }
    }
}
