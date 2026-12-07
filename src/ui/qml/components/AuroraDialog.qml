import QtQuick
import QtQuick.Layouts
import Aurora.Ui 1.0

Item {
    id: root

    property string title: ""
    property string message: ""
    property string confirmText: qsTr("OK")
    property string cancelText: qsTr("Cancel")
    property bool open: false
    property string accessibleName: root.title
    property string accessibleDescription: root.message

    signal accepted
    signal rejected

    function openDialog() {
        root.open = true
        confirmButton.forceActiveFocus()
    }

    function rejectDialog() {
        if (root.open) {
            root.open = false
            root.rejected()
        }
    }

    function acceptDialog() {
        if (root.open) {
            root.open = false
            root.accepted()
        }
    }

    anchors.fill: parent
    visible: root.open

    Accessible.role: Accessible.Dialog
    Accessible.name: root.accessibleName
    Accessible.description: root.accessibleDescription

    Component.onCompleted: {
        if (root.accessibleName === "") {
            console.warn("AuroraDialog: missing required accessibleName")
        }
    }

    Keys.onEscapePressed: function(event) {
        root.rejectDialog()
        event.accepted = true
    }

    Rectangle {
        anchors.fill: root
        color: Theme.overlayScrim

        MouseArea {
            anchors.fill: parent
            onClicked: root.rejectDialog()
        }

        Rectangle {
            id: card

            anchors.centerIn: parent
            border.color: Theme.focusRing
            border.width: 1
            color: Theme.surface
            height: col.implicitHeight + Theme.spacingXl * 2
            radius: Theme.radiusLg
            width: Math.min(parent.width - Theme.spacingXl * 2, Theme.minTargetSize * 9)

            MouseArea {
                anchors.fill: card
            }

            ColumnLayout {
                id: col

                anchors.fill: card
                anchors.margins: Theme.spacingXl
                spacing: Theme.spacingMd

                Text {
                    Layout.fillWidth: true
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLg
                    font.weight: Theme.fontWeightBold
                    text: root.title
                }

                Text {
                    Layout.fillWidth: true
                    color: Theme.onSurface
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeMd
                    text: root.message
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    spacing: Theme.spacingSm

                    AuroraButton {
                        id: cancelButton

                        accessibleName: root.cancelText
                        text: root.cancelText

                        onClicked: root.rejectDialog()
                    }

                    AuroraButton {
                        id: confirmButton

                        accessibleName: root.confirmText
                        primary: true
                        text: root.confirmText

                        onClicked: root.acceptDialog()
                    }
                }
            }
        }
    }
}
